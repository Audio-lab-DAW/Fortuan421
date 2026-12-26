// Fortuan Native (task NUI stage 3): the Windows platform layer. Win32 window, ONE DXGI flip-model swap chain per window
// that Skia (Ganesh, Direct3D 12) draws into, frame clock = the swap chain's frame-latency waitable object (one frame in
// flight, display rate, no frames while the app core has nothing to draw). Input: mouse, wheel and precision touchpad
// (Ctrl + wheel = pinch), touch-screen pinch (WM_GESTURE), keyboard + text (WM_CHAR, input method composition), native
// menu bar, full screen (borderless, F11), per-monitor DPI v2, clipboard, open dialog, file drag and drop.
// Settings in %APPDATA%\Fortuan Native (never the Electron app's folder).
//   "Fortuan Native.exe" --selftest <dir>          offscreen Direct3D check (CI; falls back to WARP without a GPU)
//   "Fortuan Native.exe" --selftest-window <dir>   opens the window, runs 4 s, writes window.json
#include <windows.h>
#include <windowsx.h>
#include <appmodel.h>   // is this the copy from the Microsoft Store
#include <commdlg.h>
#include <dwmapi.h>
#include <imm.h>
#include <shellapi.h>
#include <shlobj.h>
#include <tlhelp32.h>
#include <d3d12.h>
#include <dxgi1_6.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#ifdef small  // rpcndr.h: #define small char (a field name in the device pictures)
#undef small
#endif
#include "fn_version.h"
#include "bench/b1.h"
#include "core/app_core.h"
#include "frame/relaunch.h"
#include "core/shader_cache.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkColorSpace.h"
#include "include/core/SkSurface.h"
#include "include/gpu/GpuTypes.h"
#include "include/gpu/ganesh/GrBackendSurface.h"
#include "include/gpu/ganesh/GrDirectContext.h"
#include "include/gpu/ganesh/SkSurfaceGanesh.h"
#include "include/gpu/ganesh/d3d/GrD3DBackendContext.h"
#include "include/gpu/ganesh/d3d/GrD3DTypes.h"
#include "platform/fontmgr.h"
#include "frame/update_install.h"
#include "platform/gpu_selftest.h"
#include "platform/input_devices.h"
#include "platform/window_place.h"

#pragma comment(lib, "imm32.lib")

namespace {

constexpr int kBuffers = 3;
constexpr UINT kSwapFlags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
constexpr UINT kCmdBase = 1000;
constexpr UINT kEngineReady = WM_APP + 42;  // posted by the engine's threads (wakeFromThread)
constexpr UINT kPopMenu = WM_APP + 43;      // the menu button was clicked (popMenuBar)
constexpr ULONG_PTR kSongHandOver = 0x421;  // WM_COPYDATA: a song path from a second copy that was started with one

double nowSec() {
  using namespace std::chrono;
  return duration<double>(steady_clock::now().time_since_epoch()).count();
}

std::string toUtf8(const std::wstring& w) {
  if (w.empty()) return {};
  int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
  std::string s(n, '\0');
  WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr);
  return s;
}
std::wstring toWide(const std::string& s) {
  if (s.empty()) return {};
  int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
  std::wstring w(n, L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
  return w;
}

uint32_t mods() {
  uint32_t m = 0;
  if (GetKeyState(VK_SHIFT) & 0x8000) m |= fn::kShift;
  if (GetKeyState(VK_CONTROL) & 0x8000) m |= fn::kCtrl;
  if (GetKeyState(VK_MENU) & 0x8000) m |= fn::kAlt;
  if ((GetKeyState(VK_LWIN) | GetKeyState(VK_RWIN)) & 0x8000) m |= fn::kCmd;
  return m;
}

// the key's place on the keyboard (fn::KeyEvent::pos), from its scan code
static uint8_t posOf(LPARAM lp) {
  const int sc = (int)((lp >> 16) & 0xff);
  if (lp & (1 << 24)) return 0;  // the extended keys (arrows, the number pad's /)
  if (sc == 0x29) return 1;
  if (sc >= 0x02 && sc <= 0x0D) return (uint8_t)sc;                // 1 .. =
  if (sc >= 0x10 && sc <= 0x1B) return (uint8_t)(14 + sc - 0x10);  // Q row
  if (sc >= 0x1E && sc <= 0x28) return (uint8_t)(26 + sc - 0x1E);  // A row
  if (sc >= 0x2C && sc <= 0x35) return (uint8_t)(37 + sc - 0x2C);  // Z row
  return 0;
}
fn::Key keyOf(WPARAM vk) {
  switch (vk) {
    case VK_ESCAPE: return fn::Key::Escape;
    case VK_RETURN: return fn::Key::Enter;
    case VK_TAB: return fn::Key::Tab;
    case VK_BACK: return fn::Key::Backspace;
    case VK_DELETE: return fn::Key::Delete;
    case VK_SPACE: return fn::Key::Space;
    case VK_LEFT: return fn::Key::Left;
    case VK_RIGHT: return fn::Key::Right;
    case VK_UP: return fn::Key::Up;
    case VK_DOWN: return fn::Key::Down;
    case VK_HOME: return fn::Key::Home;
    case VK_END: return fn::Key::End;
    case VK_PRIOR: return fn::Key::PageUp;
    case VK_NEXT: return fn::Key::PageDown;
    case VK_F1: return fn::Key::F1;
    case VK_F6: return fn::Key::F6;
    case VK_F11: return fn::Key::F11;
    case VK_F9: return fn::Key::F9;
    case VK_F10: return fn::Key::F10;
    case VK_F12: return fn::Key::F12;
    case VK_F2: return fn::Key::F2;
    case VK_F3: return fn::Key::F3;
    case VK_F4: return fn::Key::F4;
    case VK_F5: return fn::Key::F5;
    case VK_F7: return fn::Key::F7;
    case VK_F8: return fn::Key::F8;
    case VK_INSERT: return fn::Key::Insert;
    case VK_OEM_1: return fn::Key::Semicolon;
    case VK_OEM_7: return fn::Key::Quote;
    case VK_OEM_4: return fn::Key::LeftBracket;
    case VK_OEM_6: return fn::Key::RightBracket;
    case VK_OEM_5: return fn::Key::Backslash;
    case VK_OEM_PERIOD: case VK_DECIMAL: return fn::Key::Period;
    case VK_OEM_PLUS: case VK_ADD: return fn::Key::Plus;
    case VK_OEM_MINUS: case VK_SUBTRACT: return fn::Key::Minus;
    case VK_OEM_COMMA: return fn::Key::Comma;
    case VK_OEM_3: return fn::Key::Grave;
    case VK_OEM_2: case VK_DIVIDE: return fn::Key::Slash;
    case VK_OEM_102: return fn::Key::Iso;
    default:
      if (vk >= VK_F13 && vk <= VK_F24) return fn::Key(int(fn::Key::F13) + int(vk - VK_F13));
      return ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) ? fn::letterKey((char)vk) : fn::Key::Unknown;
  }
}

fn::Key padOf(WPARAM vk, LPARAM lp) {  // the numeric keypad (with Num Lock on)
  if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) return fn::Key(int(fn::Key::Pad0) + int(vk - VK_NUMPAD0));
  switch (vk) {
    case VK_RETURN: return (lp >> 24) & 1 ? fn::Key::PadEnter : fn::Key::Unknown;  // the extended Enter
    case VK_ADD: return fn::Key::PadPlus;
    case VK_SUBTRACT: return fn::Key::PadMinus;
    case VK_MULTIPLY: return fn::Key::PadStar;
    case VK_DIVIDE: return fn::Key::PadSlash;
    case VK_DECIMAL: return fn::Key::PadPeriod;
    default: return fn::Key::Unknown;
  }
}

std::wstring shortcutText(const fn::MenuItem& it) {
  if (!it.keyText.empty()) return L"\t" + toWide(it.keyText);  // every key of the command, the ones without Ctrl too
  std::wstring k;
  switch (it.key) {
    case fn::Key::Plus: k = L"+"; break;
    case fn::Key::Minus: k = L"-"; break;
    case fn::Key::Comma: k = L","; break;
    case fn::Key::Slash: k = L"/"; break;
    case fn::Key::Unknown: return L"";
    default: {
      const char c = fn::keyChar(it.key);
      k = std::wstring(1, c ? (wchar_t)c : L'?');
    }
  }
  return std::wstring(L"\tCtrl+") + (it.altShortcut ? L"Alt+" : L"") + (it.shiftShortcut ? L"Shift+" : L"") + k;
}

// ONE Direct3D 12 device, queue and Skia context for the app.
struct Gpu {
  gr_cp<IDXGIFactory4> factory;
  gr_cp<IDXGIAdapter1> adapter;
  gr_cp<ID3D12Device> device;
  gr_cp<ID3D12CommandQueue> queue;
  fn::ShaderCache shaders;  // ctx uses it: declared before it
  int warmed = 0;
  sk_sp<GrDirectContext> ctx;
  std::string name = "Direct3D 12";
  bool make() {
    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) return false;
    for (UINT i = 0;; ++i) {  // first hardware adapter that does Direct3D 12
      gr_cp<IDXGIAdapter1> a;
      if (factory->EnumAdapters1(i, &a) == DXGI_ERROR_NOT_FOUND) break;
      DXGI_ADAPTER_DESC1 d;
      a->GetDesc1(&d);
      if (d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) continue;
      gr_cp<ID3D12Device> dev;
      if (SUCCEEDED(D3D12CreateDevice(a.get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&dev)))) {
        adapter = a;
        device = dev;
        break;
      }
    }
    if (!device) {  // no GPU (CI machines): Microsoft's software rasterizer
      gr_cp<IDXGIAdapter1> warp;
      if (FAILED(factory->EnumWarpAdapter(IID_PPV_ARGS(&warp)))) return false;
      if (FAILED(D3D12CreateDevice(warp.get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device)))) return false;
      adapter = warp;
      name = "Direct3D 12 (WARP)";
    }
    D3D12_COMMAND_QUEUE_DESC qd = {};
    qd.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    if (FAILED(device->CreateCommandQueue(&qd, IID_PPV_ARGS(&queue)))) return false;
    GrD3DBackendContext bc;
    bc.fAdapter = adapter;
    bc.fDevice = device;
    bc.fQueue = queue;
    GrContextOptions opts;
    opts.fPersistentCache = &shaders;
    ctx = GrDirectContext::MakeDirect3D(bc, opts);
    return ctx != nullptr;
  }
  // the shaders kept from earlier runs, before the first frame (task ONE)
  void openShaders(const std::string& settingsDir) {
    shaders.open(settingsDir, name + " " + adapterId());
    warmed = shaders.warm(ctx.get(), 150);
  }
  std::string adapterId() const {
    DXGI_ADAPTER_DESC1 d = {};
    if (adapter) adapter->GetDesc1(&d);
    LARGE_INTEGER v = {};  // the driver's version
    if (adapter) adapter->CheckInterfaceSupport(__uuidof(IDXGIDevice), &v);
    return std::to_string(d.VendorId) + ":" + std::to_string(d.DeviceId) + ":" + std::to_string(v.QuadPart);
  }
};
Gpu gGpu;

struct GpuDone {
  double* slot;
};
void onGpuDone(void* c, const skgpu::GpuStats& s) {
  auto* d = static_cast<GpuDone*>(c);
  if (s.elapsedTime) *d->slot = s.elapsedTime / 1e6;
  delete d;
}

}  // namespace

class WinWindow;
static WinWindow* gMain = nullptr;

// ---------------------------------------------------------------------------------------------------------------
class WinWindow : public fn::Host {
 public:
  HWND hwnd = nullptr;
  std::unique_ptr<fn::AppCore> core;
  sk_sp<SkFontMgr> fm = fn::makeSystemFontMgr();
  gr_cp<IDXGISwapChain3> swap;
  HANDLE waitable = nullptr;
  gr_cp<ID3D12Resource> buffers[kBuffers];
  sk_sp<SkSurface> surfaces[kBuffers];
  gr_cp<ID3D12Fence> fence;
  HANDLE fenceEvent = nullptr;
  uint64_t fenceVal = 0, bufferFence[kBuffers] = {};
  int width = 0, height = 0;
  double lastFrame = -1, gpuMs = -1;
  bool haveSlot = false, skipped = false;  // task SPB: a frame slot not used yet; the last turn presented nothing
  bool wantFrame = true, inSizeMove = false, fullScreen = false;
  WINDOWPLACEMENT placement = {sizeof(WINDOWPLACEMENT)};
  LONG_PTR savedStyle = 0;
  float pinchDist = 0;
  std::string selftestDir;
  double selftestStart = -1;
  // GPU time: two timestamp queries around Skia's command lists per back buffer (Ganesh D3D has no GPU stats)
  gr_cp<ID3D12QueryHeap> qheap;
  gr_cp<ID3D12Resource> readback;
  gr_cp<ID3D12CommandAllocator> qalloc[kBuffers];
  gr_cp<ID3D12GraphicsCommandList> qbegin[kBuffers], qend[kBuffers];
  bool qused[kBuffers] = {};
  double tsFreq = 0;

  void makeTimers() {
    D3D12_QUERY_HEAP_DESC hd = {};
    hd.Type = D3D12_QUERY_HEAP_TYPE_TIMESTAMP;
    hd.Count = 2 * kBuffers;
    if (FAILED(gGpu.device->CreateQueryHeap(&hd, IID_PPV_ARGS(&qheap)))) return;
    D3D12_HEAP_PROPERTIES hp = {};
    hp.Type = D3D12_HEAP_TYPE_READBACK;
    D3D12_RESOURCE_DESC rd = {};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = 2 * kBuffers * sizeof(uint64_t);
    rd.Height = 1;
    rd.DepthOrArraySize = 1;
    rd.MipLevels = 1;
    rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    if (FAILED(gGpu.device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
                                                    IID_PPV_ARGS(&readback)))) { qheap.reset(); return; }
    UINT64 f = 0;
    gGpu.queue->GetTimestampFrequency(&f);
    tsFreq = (double)f;
    for (int i = 0; i < kBuffers; ++i) {
      if (FAILED(gGpu.device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&qalloc[i]))) ||
          FAILED(gGpu.device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, qalloc[i].get(), nullptr, IID_PPV_ARGS(&qbegin[i]))) ||
          FAILED(gGpu.device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, qalloc[i].get(), nullptr, IID_PPV_ARGS(&qend[i])))) {
        qheap.reset();
        return;
      }
      qbegin[i]->Close();
      qend[i]->Close();
    }
  }
  // called after this buffer's fence passed: read its last frame's two timestamps
  void readTimer(UINT idx) {
    if (!qheap || !qused[idx] || tsFreq <= 0) return;
    D3D12_RANGE r = {idx * 2 * sizeof(uint64_t), (idx * 2 + 2) * sizeof(uint64_t)};
    void* p = nullptr;
    if (SUCCEEDED(readback->Map(0, &r, &p))) {
      const uint64_t* t = reinterpret_cast<const uint64_t*>(static_cast<const char*>(p) + r.Begin);
      if (t[1] > t[0]) gpuMs = (t[1] - t[0]) * 1000.0 / tsFreq;
      D3D12_RANGE none = {0, 0};
      readback->Unmap(0, &none);
    }
  }
  void stamp(UINT idx, bool begin) {
    if (!qheap) return;
    ID3D12GraphicsCommandList* l = begin ? qbegin[idx].get() : qend[idx].get();
    if (begin) qalloc[idx]->Reset();
    l->Reset(qalloc[idx].get(), nullptr);
    l->EndQuery(qheap.get(), D3D12_QUERY_TYPE_TIMESTAMP, idx * 2 + (begin ? 0 : 1));
    if (!begin) l->ResolveQueryData(qheap.get(), D3D12_QUERY_TYPE_TIMESTAMP, idx * 2, 2, readback.get(), idx * 2 * sizeof(uint64_t));
    l->Close();
    ID3D12CommandList* lists[] = {l};
    gGpu.queue->ExecuteCommandLists(1, lists);
    if (!begin) qused[idx] = true;
  }

  // ---- fn::Host ----
  HCURSOR cursor = LoadCursorW(nullptr, IDC_ARROW);
  void setCursor(fn::Cursor c) override {  // WM_SETCURSOR shows the same one again after every move
    LPCWSTR id = IDC_ARROW;
    switch (c) {
      case fn::Cursor::Point: case fn::Cursor::Grab: case fn::Cursor::Grabbing: id = IDC_HAND; break;  // Windows has no open or closed hand
      case fn::Cursor::Text: id = IDC_IBEAM; break;
      case fn::Cursor::SizeH: id = IDC_SIZEWE; break;
      case fn::Cursor::SizeV: id = IDC_SIZENS; break;
      case fn::Cursor::Move: id = IDC_SIZEALL; break;
      case fn::Cursor::No: id = IDC_NO; break;
      case fn::Cursor::Cross: case fn::Cursor::Copy: id = IDC_CROSS; break;
      default: break;
    }
    HCURSOR own = picture(c);
    cursor = own ? own : LoadCursorW(nullptr, id);
    SetCursor(cursor);
  }
  HCURSOR pictures[fn::kOwnCursors] = {};
  HCURSOR picture(fn::Cursor c) {  // our own shapes, drawn once at the window's scale
    const int i = fn::ownCursor(c);
    if (i < 0 || i >= fn::kOwnCursors) return nullptr;
    if (pictures[i]) return pictures[i];
    std::vector<uint32_t> px;
    int side = 0;
    float hx = 0, hy = 0;
    if (!fn::cursorPicture(c, scale(), px, side, hx, hy)) return nullptr;
    for (uint32_t& v : px) v = (v & 0xff00ff00u) | ((v & 0xff) << 16) | ((v >> 16) & 0xff);  // RGBA to BGRA
    HBITMAP col = CreateBitmap(side, side, 1, 32, px.data()), mask = CreateBitmap(side, side, 1, 1, nullptr);
    ICONINFO ii = {FALSE, (DWORD)(hx * side / 24), (DWORD)(hy * side / 24), mask, col};
    pictures[i] = (HCURSOR)CreateIconIndirect(&ii);
    DeleteObject(col);
    DeleteObject(mask);
    return pictures[i];
  }
  void requestFrame() override {
    wantFrame = true;
    PostMessageW(hwnd, WM_NULL, 0, 0);  // wake the loop if it waits for messages only
  }
  void wakeFromThread() override { PostMessageW(hwnd, kEngineReady, 0, 0); }
  bool programRuns(const std::string& name) override {  // "Elgato Stream Deck" is StreamDeck.exe, "TourBox Console" is TourBoxConsole.exe
    std::wstring exe(name.rfind("Elgato ", 0) == 0 ? name.begin() + 7 : name.begin(), name.end());
    std::erase(exe, L' ');
    exe += L".exe";
    HANDLE all = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (all == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W p{};
    p.dwSize = sizeof p;
    bool runs = false;
    for (BOOL on = Process32FirstW(all, &p); on && !runs; on = Process32NextW(all, &p)) runs = _wcsicmp(p.szExeFile, exe.c_str()) == 0;
    CloseHandle(all);
    return runs;
  }
  bool openUrl(const std::string& url) override {
    if (url.rfind("https://", 0) != 0) return false;
    return (INT_PTR)ShellExecuteW(hwnd, L"open", std::wstring(url.begin(), url.end()).c_str(), nullptr, nullptr, SW_SHOWNORMAL) > 32;
  }
  void setClipboardText(const std::string& s) override {
    if (!OpenClipboard(hwnd)) return;
    EmptyClipboard();
    std::wstring w = toWide(s);
    HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, (w.size() + 1) * sizeof(wchar_t));
    if (g) {
      memcpy(GlobalLock(g), w.c_str(), (w.size() + 1) * sizeof(wchar_t));
      GlobalUnlock(g);
      if (!SetClipboardData(CF_UNICODETEXT, g)) GlobalFree(g);
    }
    CloseClipboard();
  }
  std::string clipboardText() override {
    std::string out;
    if (!OpenClipboard(hwnd)) return out;
    if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) {
      if (auto* p = static_cast<const wchar_t*>(GlobalLock(h))) {
        out = toUtf8(p);
        GlobalUnlock(h);
      }
    }
    CloseClipboard();
    return out;
  }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override {
    std::vector<wchar_t> buf(32768, 0);
    OPENFILENAMEW ofn = {sizeof(ofn)};
    ofn.hwndOwner = hwnd;
    ofn.lpstrFile = buf.data();
    ofn.nMaxFile = (DWORD)buf.size();
    ofn.lpstrFilter = L"All files\0*.*\0Fortuan songs\0*.421\0\0";
    ofn.Flags = OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
    std::vector<std::string> out;
    if (GetOpenFileNameW(&ofn)) {
      std::wstring dir = buf.data();
      const wchar_t* p = buf.data() + dir.size() + 1;
      if (!*p) out.push_back(toUtf8(dir));  // one file: the whole path
      for (; *p; p += wcslen(p) + 1) out.push_back(toUtf8(dir + L"\\" + p));
    }
    done(out);
  }
  void saveFileDialog(const std::string& suggested, std::function<void(std::string)> done) override {
    std::vector<wchar_t> buf(32768, 0);
    std::wstring w = toWide(suggested);
    for (wchar_t& c : w) if (c == L'/') c = L'\\';
    std::copy(w.begin(), w.begin() + (long)std::min(w.size(), buf.size() - 1), buf.begin());
    OPENFILENAMEW ofn = {sizeof(ofn)};
    ofn.hwndOwner = hwnd;
    ofn.lpstrFile = buf.data();
    ofn.nMaxFile = (DWORD)buf.size();
    ofn.lpstrFilter = L"All files\0*.*\0\0";
    ofn.Flags = OFN_EXPLORER | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST;
    done(GetSaveFileNameW(&ofn) ? toUtf8(buf.data()) : std::string());
  }
  HMENU (*buildMenu)(const std::vector<fn::Menu>&) = nullptr;
  void menusChanged() override {
    if (!core || !buildMenu) return;
    HMENU old = menuBar;
    menuBar = buildMenu(core->menusNow());
    DestroyMenu(old);
  }
  void toggleFullScreen() override {
    if (!fullScreen) {
      GetWindowPlacement(hwnd, &placement);
      savedStyle = GetWindowLongPtrW(hwnd, GWL_STYLE);
      MONITORINFO mi = {sizeof(mi)};
      GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi);
      SetWindowLongPtrW(hwnd, GWL_STYLE, savedStyle & ~WS_OVERLAPPEDWINDOW);
      fullScreen = true;  // before the window changes: WM_NCCALCSIZE and windowTop() ask
      SetWindowPos(hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left,
                   mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    } else {
      SetWindowLongPtrW(hwnd, GWL_STYLE, savedStyle);
      fullScreen = false;
      SetWindowPlacement(hwnd, &placement);
      SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                   SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }
    core->windowButton(fn::WindowPart::None, false);
    core->windowTopChanged();
    keepPlace();
  }

  // ---- no title bar and no menu bar row: the window's buttons and the menu button stand in the song tabs' row
  fn::WindowTop windowTop() override {
    fn::WindowTop t;
    t.left = 34;
    t.menu = true;  // in full screen too: there is no other way to the menu there
    t.buttons = !fullScreen;
    t.right = 0;
    t.maximized = hwnd && IsZoomed(hwnd);
    return t;
  }
  float topH = 27;
  void windowTopHeight(float h) override { topH = h; }
  POINT menuAt = {0, 0};
  void popMenuBar(float x, float y) override {
    menuAt = {(LONG)std::lround(x * scale()), (LONG)std::lround(y * scale())};
    PostMessageW(hwnd, kPopMenu, 0, 0);  // after the click that asked for it
  }
  void popMenuNow() {
    POINT p = menuAt;
    ClientToScreen(hwnd, &p);
    const bool was = inSizeMove;
    inSizeMove = true;  // Windows runs its own loop while the menu is open: the timer goes on drawing
    SetTimer(hwnd, 1, 15, nullptr);
    TrackPopupMenu(menuBar, TPM_LEFTALIGN | TPM_TOPALIGN, p.x, p.y, 0, hwnd, nullptr);
    inSizeMove = was;
    if (!was) KillTimer(hwnd, 1);
  }
  int frameY() const {  // the height of the resize edge, which a maximized window has outside its screen
    const UINT dpi = GetDpiForWindow(hwnd);
    return GetSystemMetricsForDpi(SM_CYSIZEFRAME, dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
  }
  fn::WindowPart partAt(LPARAM screen) const {  // at a point of the screen, as the messages of the frame give it
    POINT p = {GET_X_LPARAM(screen), GET_Y_LPARAM(screen)};
    ScreenToClient(hwnd, &p);
    return core->windowPart(p.x / scale(), p.y / scale());
  }
  LPARAM toClient(LPARAM screen) const {
    POINT p = {GET_X_LPARAM(screen), GET_Y_LPARAM(screen)};
    ScreenToClient(hwnd, &p);
    return MAKELPARAM(p.x, p.y);
  }
  WPARAM ncDown = 0;       // the window button being pressed (HTMINBUTTON...)
  bool altUsed = false;    // Alt was held for something else: letting go does not open the menu

  // ---- the window opens where it was left
  bool keepsPlace = false;
  fn::WindowPlace place;
  static std::vector<fn::Display> displays() {
    std::vector<fn::Display> out;
    EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR m, HDC, LPRECT, LPARAM to) -> BOOL {
      MONITORINFOEXW mi = {};
      mi.cbSize = sizeof(mi);
      if (!GetMonitorInfoW(m, &mi)) return TRUE;
      auto box = [](const RECT& r) { return fn::Box{(double)r.left, (double)r.top, (double)(r.right - r.left), (double)(r.bottom - r.top)}; };
      auto& v = *reinterpret_cast<std::vector<fn::Display>*>(to);
      fn::Display d{toUtf8(mi.szDevice), box(mi.rcMonitor), box(mi.rcWork)};
      if (mi.dwFlags & MONITORINFOF_PRIMARY) v.insert(v.begin(), std::move(d));
      else v.push_back(std::move(d));
      return TRUE;
    }, reinterpret_cast<LPARAM>(&out));
    return out;
  }
  void keepPlace() {
    if (!keepsPlace || !hwnd || IsIconic(hwnd)) return;
    const std::vector<fn::Display> d = displays();
    if (d.empty()) return;
    if (!fullScreen) {
      place.max = IsZoomed(hwnd);
      RECT r;
      if (!place.max && GetWindowRect(hwnd, &r)) place.box = {(double)r.left, (double)r.top, (double)(r.right - r.left), (double)(r.bottom - r.top)};
    }
    place.full = fullScreen;
    fn::writePlace(settingsDir(), fn::placeText(place, d));
  }
  void minimize() override { ShowWindow(hwnd, SW_MINIMIZE); }
  bool moveToTrash(const std::string& path) override {
    std::wstring w = toWide(path);
    for (wchar_t& c : w) if (c == L'/') c = L'\\';
    w.push_back(0);  // the list ends in two zeros
    SHFILEOPSTRUCTW op = {};
    op.wFunc = FO_DELETE;
    op.pFrom = w.c_str();
    op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI;
    return SHFileOperationW(&op) == 0 && !op.fAnyOperationsAborted;
  }
  void quit() override { PostMessageW(hwnd, WM_CLOSE, 0, 0); }
  void toFront() override {
    if (IsIconic(hwnd)) ShowWindow(hwnd, SW_RESTORE);
    SetForegroundWindow(hwnd);
  }
  std::string ownSettings;  // the self-tests' own settings folder: they must never touch the user's settings or crash marks
  bool installed = false;  // the app as the user opened it (not a self-test): updates may replace its folder
  std::string updatesBy() override {
    UINT32 n = 0;
    return GetCurrentPackageFullName(&n, nullptr) == APPMODEL_ERROR_NO_PACKAGE ? "" : "Microsoft Store";
  }
  std::string appPath() override {
    if (!installed || !updatesBy().empty()) return {};  // Windows keeps the Store's folder locked, the Store replaces it
    std::wstring p(32768, 0);
    p.resize(GetModuleFileNameW(nullptr, p.data(), (DWORD)p.size()));
    return toUtf8(p.substr(0, p.find_last_of(L'\\')));
  }
  std::string libraryDir() override {
    PWSTR p = nullptr;
    std::wstring d;
    if (ownSettings.empty() && SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Music, 0, nullptr, &p))) d = p;
    CoTaskMemFree(p);
    return d.empty() ? fn::Host::libraryDir() : toUtf8(d + L"\\Fortuan\\User Library");
  }
  std::string settingsDir() override {
    if (!ownSettings.empty()) {
      std::error_code ec;
      std::filesystem::create_directories(std::filesystem::u8path(ownSettings), ec);
      return ownSettings;
    }
    PWSTR p = nullptr;
    std::wstring d;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &p))) d = std::wstring(p) + L"\\Fortuan Native";
    CoTaskMemFree(p);
    if (!d.empty()) CreateDirectoryW(d.c_str(), nullptr);
    return toUtf8(d);
  }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return gGpu.name; }
  std::vector<fn::MouseDevice> mice() override { return fn::platform::connectedMice(); }
  fn::KeyboardInfo keyboard() override { return fn::platform::connectedKeyboard(); }
  int systemDark() override {
    DWORD v = 1, n = sizeof(v);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme",
                     RRF_RT_REG_DWORD, nullptr, &v, &n) != ERROR_SUCCESS) return -1;
    return v ? 0 : 1;
  }
  int reduceMotion() override {
    BOOL on = TRUE;
    return SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &on, 0) ? (on ? 0 : 1) : -1;
  }
  UINT_PTR lastLater = 100;  // every call its own timer: a short one must not take the place of a long one
  void callLater(double seconds) override { SetTimer(hwnd, ++lastLater, (UINT)std::clamp(seconds * 1000, 10.0, 86400000.0), nullptr); }
  void keepAwake(bool on) override { SetThreadExecutionState(ES_CONTINUOUS | (on ? ES_SYSTEM_REQUIRED | ES_DISPLAY_REQUIRED : 0)); }
  double displayHz() override {
    if (!hwnd) return 60;
    MONITORINFOEXW mi = {};
    mi.cbSize = sizeof(mi);
    GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi);
    DEVMODEW dm = {};
    dm.dmSize = sizeof(dm);
    if (EnumDisplaySettingsW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm) && dm.dmDisplayFrequency > 1)
      return dm.dmDisplayFrequency;
    return 60;
  }

  bool screenPoint(float x, float y, double& sx, double& sy) override {  // task NUI13: where a plug-in panel goes
    if (!hwnd) return false;
    const float k = scale();
    POINT p = {(LONG)std::lround(x * k), (LONG)std::lround(y * k)};
    if (!ClientToScreen(hwnd, &p)) return false;
    sx = p.x;
    sy = p.y;
    return true;
  }

  HMENU menuBar = nullptr;
  float scale() const { return hwnd ? GetDpiForWindow(hwnd) / 96.f : 1.f; }
  // the input method's candidate window opens at the focused text field's caret (points -> pixels)
  void setTextInputRect(float x, float y, float w, float h) override {
    if (!hwnd) return;
    if (HIMC imc = ImmGetContext(hwnd)) {
      const float s = scale();
      COMPOSITIONFORM cf{CFS_POINT, {LONG(x * s), LONG(y * s)}, {}};
      ImmSetCompositionWindow(imc, &cf);
      CANDIDATEFORM cand{0, CFS_EXCLUDE, {LONG(x * s), LONG(y * s)}, {LONG(x * s), LONG(y * s), LONG((x + w) * s), LONG((y + h) * s)}};
      ImmSetCandidateWindow(imc, &cand);
      ImmReleaseContext(hwnd, imc);
    }
  }

  // ---- swap chain ----
  void releaseBuffers() {
    if (gGpu.ctx) gGpu.ctx->flushAndSubmit(GrSyncCpu::kYes);
    waitAll();
    for (int i = 0; i < kBuffers; ++i) {
      surfaces[i].reset();
      buffers[i].reset();
    }
  }
  void waitAll() {
    if (!fence) return;
    if (fence->GetCompletedValue() < fenceVal) {
      fence->SetEventOnCompletion(fenceVal, fenceEvent);
      WaitForSingleObject(fenceEvent, INFINITE);
    }
  }
  bool makeBuffers() {
    SkSurfaceProps props(0, kUnknown_SkPixelGeometry);
    for (int i = 0; i < kBuffers; ++i) {
      if (FAILED(swap->GetBuffer(i, IID_PPV_ARGS(&buffers[i])))) return false;
      GrD3DTextureResourceInfo info;
      info.fResource.retain(buffers[i].get());  // shares, never adopts (the info's constructor would adopt)
      info.fResourceState = D3D12_RESOURCE_STATE_PRESENT;
      info.fFormat = DXGI_FORMAT_R8G8B8A8_UNORM;
      info.fSampleCount = 1;
      info.fLevelCount = 1;
      info.fSampleQualityPattern = 0;
      GrBackendRenderTarget rt(width, height, info);
      surfaces[i] = SkSurfaces::WrapBackendRenderTarget(gGpu.ctx.get(), rt, kTopLeft_GrSurfaceOrigin,
                                                        kRGBA_8888_SkColorType, SkColorSpace::MakeSRGB(), &props);
      if (!surfaces[i]) return false;
    }
    return true;
  }
  bool makeSwapChain() {
    RECT r;
    GetClientRect(hwnd, &r);
    width = std::max(1L, r.right - r.left);
    height = std::max(1L, r.bottom - r.top);
    DXGI_SWAP_CHAIN_DESC1 sd = {};
    sd.Width = width;
    sd.Height = height;
    sd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.SampleDesc.Count = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.BufferCount = kBuffers;
    sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    sd.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
    sd.Flags = kSwapFlags;
    gr_cp<IDXGISwapChain1> sc1;
    if (FAILED(gGpu.factory->CreateSwapChainForHwnd(gGpu.queue.get(), hwnd, &sd, nullptr, nullptr, &sc1))) return false;
    if (FAILED(sc1->QueryInterface(IID_PPV_ARGS(&swap)))) return false;
    gGpu.factory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);
    swap->SetMaximumFrameLatency(1);
    waitable = swap->GetFrameLatencyWaitableObject();
    if (FAILED(gGpu.device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence)))) return false;
    fenceEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    makeTimers();
    return makeBuffers();
  }
  void resize() {
    if (!swap) return;
    RECT r;
    GetClientRect(hwnd, &r);
    int w = std::max(1L, r.right - r.left), h = std::max(1L, r.bottom - r.top);
    if (w == width && h == height) return;
    releaseBuffers();
    width = w;
    height = h;
    swap->ResizeBuffers(0, w, h, DXGI_FORMAT_UNKNOWN, kSwapFlags);
    makeBuffers();
    if (core) core->resized();
  }

  // the window check (--selftest-window): 2 s with every frame presented, then 2 s as in use, where unchanged frames are skipped
  void selftestStep(double now) {
    if (selftestDir.empty()) return;
    if (selftestStart < 0) selftestStart = now;
    if (now - selftestStart < 2) core->ui().presentNext();
    if (now - selftestStart <= 4) return;
    const auto& st = core->stats();
    std::ofstream(selftestDir + "/window.json")
        << "{\"fps\":" << (st.avgInterval() > 0 ? 1000 / st.avgInterval() : 0) << ",\"ui_ms\":" << st.avgCpu()
        << ",\"gpu_ms\":" << st.avgGpu() << ",\"display_hz\":" << displayHz() << ",\"frames\":" << st.drawn()
        << ",\"skipped\":" << core->ui().stats().framesSkipped << "}\n";
    core->askToSave = false;
    quit();
  }

  void render() {
    if (!core || !swap) return;
    const double now = nowSec();
    auto t0 = std::chrono::steady_clock::now();
    // task SPB: nothing on the screen changed: no copy, no Present. The frame slot the clock waited for stays ours
    // (haveSlot), so the next turn paces on the desktop's refresh instead of waiting for a slot nobody gives back.
    if (!core->prepare(width, height, scale(), now)) {
      lastFrame = now;
      selftestStep(now);
      skipped = true;
      return;
    }
    haveSlot = skipped = false;
    const UINT idx = swap->GetCurrentBackBufferIndex();
    if (fence->GetCompletedValue() < bufferFence[idx]) {  // this buffer's last frame is still on the GPU
      fence->SetEventOnCompletion(bufferFence[idx], fenceEvent);
      WaitForSingleObject(fenceEvent, INFINITE);
    }
    readTimer(idx);
    SkSurface* s = surfaces[idx].get();
    if (!s) return;
    core->draw(s->getCanvas(), width, height, scale(), now);
    GrFlushInfo fi;
    fi.fGpuStatsFlags = skgpu::GpuStatsFlags::kElapsedTime;
    fi.fFinishedWithStatsProc = onGpuDone;
    fi.fFinishedContext = new GpuDone{&gpuMs};
    gGpu.ctx->flush(s, SkSurfaces::BackendSurfaceAccess::kPresent, fi);  // records Skia's lists; submit executes them
    stamp(idx, true);
    gGpu.ctx->submit();
    stamp(idx, false);
    swap->Present(1, 0);
    gGpu.queue->Signal(fence.get(), ++fenceVal);
    bufferFence[idx] = fenceVal;
    gGpu.ctx->checkAsyncWorkCompletion();
    double cpu = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    double interval = lastFrame > 0 ? (now - lastFrame) * 1000 : 0;
    lastFrame = now;
    core->frameDone({cpu, gpuMs, interval > 0 && interval < 250 ? interval : -1});  // a lone frame after a rest: no interval

    selftestStep(now);
  }

  // ---- input ----
  fn::PointerEvent ptr(fn::PointerEvent::Kind k, LPARAM lp, int button, int clicks = 1) {
    const float s = scale();
    fn::PointerEvent e;
    e.kind = k;
    e.x = GET_X_LPARAM(lp) / s;
    e.y = GET_Y_LPARAM(lp) / s;
    e.button = button;
    e.clicks = clicks;
    e.mods = mods();
    return e;
  }
  void wheel(WPARAM wp, LPARAM lp, bool horizontal) {
    POINT p = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
    ScreenToClient(hwnd, &p);
    const float s = scale();
    const int delta = GET_WHEEL_DELTA_WPARAM(wp);
    fn::ScrollEvent e;
    e.x = p.x / s;
    e.y = p.y / s;
    // Windows tells of a pinch on a precision touchpad as a turned wheel with Ctrl, though nobody holds the key
    if (!horizontal && (GET_KEYSTATE_WPARAM(wp) & MK_CONTROL) && !(GetKeyState(VK_CONTROL) & 0x8000)) {
      core->pinch({e.x, e.y, std::exp(delta * 0.0034f), fn::Phase::Change, mods()});
      return;
    }
    e.precise = (delta % WHEEL_DELTA) != 0;  // precision touchpads send small steps
    const float pts = delta * (48.f / WHEEL_DELTA);  // one notch = three 16-point lines
    if (horizontal) e.dx = -pts; else e.dy = pts;
    e.mods = mods();
    core->scroll(e);
  }
};

// ---------------------------------------------------------------------------------------------------------------
static void fillMenu(HMENU into, const std::vector<fn::MenuItem>& items) {
  for (const fn::MenuItem& it : items) {
    if (it.title.empty()) {
      AppendMenuW(into, MF_SEPARATOR, 0, nullptr);
      continue;
    }
    if (!it.sub.empty()) {
      HMENU sub = CreatePopupMenu();
      fillMenu(sub, it.sub);
      AppendMenuW(into, MF_POPUP, (UINT_PTR)sub, toWide(it.title).c_str());
      continue;
    }
    std::wstring t = toWide(it.title) + shortcutText(it);
    AppendMenuW(into, MF_STRING, kCmdBase + (UINT)it.cmd, t.c_str());
  }
}

static HMENU buildMenuBar(const std::vector<fn::Menu>& menus) {
  HMENU bar = CreatePopupMenu();  // opened by the button in the tabs' row, Alt or F10
  for (const fn::Menu& m : menus) {
    HMENU sub = CreatePopupMenu();
    if (m.title == "Window") {
      AppendMenuW(sub, MF_STRING, kCmdBase + (UINT)fn::Command::Minimize, L"Minimize");
      AppendMenuW(sub, MF_SEPARATOR, 0, nullptr);
    }
    fillMenu(sub, m.items);
    if (m.title == "File") {
      AppendMenuW(sub, MF_SEPARATOR, 0, nullptr);
      AppendMenuW(sub, MF_STRING, kCmdBase + (UINT)fn::Command::Quit, L"Exit\tAlt+F4");
    }
    if (m.title == "Help") {
      AppendMenuW(sub, MF_SEPARATOR, 0, nullptr);
      AppendMenuW(sub, MF_STRING, kCmdBase + (UINT)fn::Command::About, L"About Fortuan");
    }
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)sub, toWide(m.title).c_str());
  }
  return bar;
}

static int heldOf(WPARAM wp) {  // PointerEvent::held
  return (wp & MK_LBUTTON ? 1 : 0) | (wp & MK_RBUTTON ? 2 : 0) | (wp & MK_MBUTTON ? 4 : 0) | (wp & MK_XBUTTON1 ? 8 : 0) | (wp & MK_XBUTTON2 ? 16 : 0);
}

static LRESULT CALLBACK wndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
  WinWindow* w = gMain;
  if (!w || !w->core || w->hwnd != h) return DefWindowProcW(h, msg, wp, lp);
  switch (msg) {
    case WM_CLOSE: if (w->core->closeAsked()) DestroyWindow(h); return 0;
    // log off / shut down: Windows sends no WM_CLOSE, so the song is kept here
    case WM_ENDSESSION: if (wp) { w->keepPlace(); w->core->endNow(); } return 0;
    case kPopMenu: w->popMenuNow(); return 0;
    case kEngineReady: if (w->core) w->core->engineReady(); return 0;
    case WM_DESTROY: w->keepPlace(); w->core->frame().shutdown(); PostQuitMessage(0); return 0;
    case WM_SIZE:
      w->core->appShown(wp != SIZE_MINIMIZED);
      if (wp != SIZE_MINIMIZED) {
        w->core->windowMoved();
        w->core->windowTopChanged();  // maximized or not
        w->resize();
        if (!w->inSizeMove) w->keepPlace();
        w->render();  // draw at once while the edge is dragged
      }
      return 0;
    case WM_PAINT: {
      PAINTSTRUCT ps;
      BeginPaint(h, &ps);
      EndPaint(h, &ps);
      if (w->core) w->core->ui().presentNext();
      w->requestFrame();
      return 0;
    }
    case WM_ERASEBKGND: return 1;
    // The window has a frame at its sides and foot (Windows' own edges, shadow and round corners) and none at its top.
    case WM_NCCALCSIZE: {
      if (!wp || w->fullScreen) break;
      RECT& r = reinterpret_cast<NCCALCSIZE_PARAMS*>(lp)->rgrc[0];
      const LONG top = r.top;
      DefWindowProcW(h, msg, wp, lp);
      r.top = top + (IsZoomed(h) ? w->frameY() : 0);
      return 0;
    }
    case WM_NCACTIVATE: return DefWindowProcW(h, msg, wp, -1);  // -1: no old title bar is painted
    case WM_NCHITTEST: {
      const LRESULT edge = DefWindowProcW(h, msg, wp, lp);
      if (edge != HTCLIENT || w->fullScreen) return edge;
      RECT c;
      GetClientRect(h, &c);
      POINT p = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
      ScreenToClient(h, &p);
      const LONG grip = (LONG)std::lround(4 * w->scale());
      if (!IsZoomed(h) && p.y < grip) return p.x < 2 * grip ? HTTOPLEFT : p.x >= c.right - 2 * grip ? HTTOPRIGHT : HTTOP;
      switch (w->partAt(lp)) {
        case fn::WindowPart::Drag: return HTCAPTION;
        case fn::WindowPart::Minimize: return HTMINBUTTON;
        case fn::WindowPart::Maximize: return HTMAXBUTTON;  // Windows 11 shows its snap layouts over it
        case fn::WindowPart::Close: return HTCLOSE;
        default: return HTCLIENT;
      }
    }
    case WM_NCMOUSEMOVE: {
      TRACKMOUSEEVENT t = {sizeof(t), TME_LEAVE | TME_NONCLIENT, h, 0};
      TrackMouseEvent(&t);
      const bool button = wp == HTMINBUTTON || wp == HTMAXBUTTON || wp == HTCLOSE;
      const fn::WindowPart part = button ? w->partAt(lp) : fn::WindowPart::None;
      w->core->windowButton(w->ncDown && w->ncDown != wp ? fn::WindowPart::None : part, w->ncDown != 0);
      if (button) return 0;
      break;
    }
    case WM_NCMOUSELEAVE: w->ncDown = 0; w->core->windowButton(fn::WindowPart::None, false); break;
    case WM_NCLBUTTONDOWN: case WM_NCLBUTTONDBLCLK:
      if (wp == HTMINBUTTON || wp == HTMAXBUTTON || wp == HTCLOSE) {
        w->ncDown = wp;
        w->core->windowButton(w->partAt(lp), true);
        return 0;
      }
      if (wp == HTCAPTION && msg == WM_NCLBUTTONDOWN) {  // the press closes an open menu or ends typing; the rest is Windows'
        w->core->pointer(w->ptr(fn::PointerEvent::Down, w->toClient(lp), 0));
        w->core->pointer(w->ptr(fn::PointerEvent::Up, w->toClient(lp), 0));
      }
      break;
    case WM_NCLBUTTONUP: {
      const WPARAM was = w->ncDown;
      w->ncDown = 0;
      if (!was) break;
      w->core->windowButton(w->partAt(lp), false);
      if (was == wp) PostMessageW(h, WM_SYSCOMMAND, wp == HTCLOSE ? SC_CLOSE : wp == HTMINBUTTON ? SC_MINIMIZE : IsZoomed(h) ? SC_RESTORE : SC_MAXIMIZE, 0);
      return 0;
    }
    case WM_SYSCOMMAND:
      if ((wp & 0xfff0) == SC_KEYMENU && lp == 0) {  // Alt or F10 alone
        if (!w->altUsed) w->popMenuBar(0, w->topH);
        return 0;
      }
      break;
    case WM_MOVE: w->core->windowMoved(); return 0;  // task NUI13: plug-in panels follow the window
    case WM_SETTINGCHANGE:  // Windows went light or dark
      if (lp && w->core && !lstrcmpiW(reinterpret_cast<const wchar_t*>(lp), L"ImmersiveColorSet")) w->core->systemLookChanged();
      else if (wp == SPI_SETCLIENTAREAANIMATION && w->core) w->core->systemLookChanged();
      break;
    case WM_KILLFOCUS:  // no key-up comes from here on
      if (w->core) w->core->keysLost();
      break;
    case WM_ACTIVATEAPP:
      if (!wp) w->core->keysLost();
      w->core->appShown(wp != 0);
      if (wp) w->core->capsLock(GetKeyState(VK_CAPITAL) & 1);
      return 0;
    case WM_ENTERSIZEMOVE: w->inSizeMove = true; SetTimer(h, 1, 15, nullptr); return 0;  // keep animating in the modal loop
    case WM_EXITSIZEMOVE: w->inSizeMove = false; KillTimer(h, 1); w->keepPlace(); return 0;
    case WM_TIMER:
      if (wp > 100) { KillTimer(h, wp); if (w->core) w->core->timeUp(); return 0; }
      if (w->inSizeMove && w->core->needsFrame(nowSec())) w->render();
      return 0;
    case WM_DPICHANGED: {
      const RECT* r = reinterpret_cast<const RECT*>(lp);
      SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
      w->core->resized();
      return 0;
    }
    case WM_GETMINMAXINFO: {
      auto* mm = reinterpret_cast<MINMAXINFO*>(lp);
      mm->ptMinTrackSize = {(LONG)(640 * w->scale()), (LONG)(400 * w->scale())};
      return 0;
    }
    case WM_SETCURSOR:
      if (LOWORD(lp) != HTCLIENT) break;  // the window's edges keep the system's shapes
      SetCursor(w->cursor);
      return TRUE;
    case WM_MOUSEMOVE: {
      TRACKMOUSEEVENT t = {sizeof(t), TME_LEAVE, h, 0};
      TrackMouseEvent(&t);
      w->core->pointer(w->ptr(fn::PointerEvent::Move, lp, (wp & MK_RBUTTON) ? 1 : (wp & MK_MBUTTON) ? 2 : (wp & MK_XBUTTON1) ? 3 : (wp & MK_XBUTTON2) ? 4 : 0, 0));
      return 0;
    }
    case WM_MOUSELEAVE: w->core->pointer({fn::PointerEvent::Leave}); return 0;
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN:
    case WM_LBUTTONDBLCLK: case WM_RBUTTONDBLCLK: case WM_MBUTTONDBLCLK: {
      SetCapture(h);
      if (GetKeyState(VK_MENU) < 0) w->altUsed = true;
      int b = (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONDBLCLK) ? 0 : (msg == WM_RBUTTONDOWN || msg == WM_RBUTTONDBLCLK) ? 1 : 2;
      bool dbl = msg == WM_LBUTTONDBLCLK || msg == WM_RBUTTONDBLCLK || msg == WM_MBUTTONDBLCLK;
      fn::PointerEvent e = w->ptr(fn::PointerEvent::Down, lp, b, dbl ? 2 : 1);
      e.held = heldOf(wp);
      w->core->pointer(e);
      return 0;
    }
    case WM_LBUTTONUP: case WM_RBUTTONUP: case WM_MBUTTONUP: {
      ReleaseCapture();
      int b = msg == WM_LBUTTONUP ? 0 : msg == WM_RBUTTONUP ? 1 : 2;
      w->core->pointer(w->ptr(fn::PointerEvent::Up, lp, b));
      return 0;
    }
    // the side buttons: Windows wants TRUE for them, and nothing is passed on (it would send Back or Forward)
    case WM_XBUTTONDOWN: case WM_XBUTTONDBLCLK: {
      SetCapture(h);
      if (GetKeyState(VK_MENU) < 0) w->altUsed = true;
      fn::PointerEvent e = w->ptr(fn::PointerEvent::Down, lp, HIWORD(wp) == XBUTTON2 ? 4 : 3, msg == WM_XBUTTONDBLCLK ? 2 : 1);
      e.held = heldOf(LOWORD(wp));
      w->core->pointer(e);
      return TRUE;
    }
    case WM_XBUTTONUP:
      ReleaseCapture();
      w->core->pointer(w->ptr(fn::PointerEvent::Up, lp, HIWORD(wp) == XBUTTON2 ? 4 : 3));
      return TRUE;
    case WM_MOUSEWHEEL: if (GetKeyState(VK_MENU) < 0) w->altUsed = true; w->wheel(wp, lp, false); return 0;
    case WM_MOUSEHWHEEL: w->wheel(wp, lp, true); return 0;
    case WM_GESTURE: {  // touch-screen pinch
      GESTUREINFO gi = {sizeof(gi)};
      if (GetGestureInfo((HGESTUREINFO)lp, &gi) && gi.dwID == GID_ZOOM) {
        float dist = (float)(gi.ullArguments & 0xFFFFFFFF);
        POINT p = {gi.ptsLocation.x, gi.ptsLocation.y};
        ScreenToClient(h, &p);
        const float s = w->scale();
        if (gi.dwFlags & GF_BEGIN) {
          w->pinchDist = dist;
          w->core->pinch({p.x / s, p.y / s, 1.f, fn::Phase::Begin});
        } else if (w->pinchDist > 0 && dist > 0) {
          w->core->pinch({p.x / s, p.y / s, dist / w->pinchDist, (gi.dwFlags & GF_END) ? fn::Phase::End : fn::Phase::Change});
          w->pinchDist = dist;
        }
        CloseGestureInfoHandle((HGESTUREINFO)lp);
        return 0;
      }
      break;
    }
    case WM_KEYDOWN: case WM_SYSKEYDOWN: {
      fn::Key k = keyOf(wp);
      if (!(lp & (1 << 30))) w->altUsed = wp != VK_MENU && wp != VK_F10 && GetKeyState(VK_MENU) < 0;
      w->core->modifiers(mods());
      w->core->capsLock(GetKeyState(VK_CAPITAL) & 1);
      w->core->key({true, (lp & (1 << 30)) != 0, k, mods(), posOf(lp), padOf(wp, lp)});
      if (wp == VK_F10) return 0;  // Back to Arrangement, as in Ableton Live: it does not open the menu here
      if (msg == WM_SYSKEYDOWN && wp != VK_F4) break;  // Alt opens the menu
      return 0;
    }
    case WM_KEYUP: case WM_SYSKEYUP:
      w->core->modifiers(mods());
      w->core->capsLock(GetKeyState(VK_CAPITAL) & 1);
      w->core->key({false, false, keyOf(wp), mods(), posOf(lp), padOf(wp, lp)});
      break;
    case WM_SYSCHAR: if (wp == L' ') break; return 0;  // Alt + a letter is a shortcut: no beep (Alt+Space stays the window's own menu)
    case WM_CHAR: {
      static wchar_t high = 0;
      wchar_t c = (wchar_t)wp;
      if (c >= 0xD800 && c < 0xDC00) { high = c; return 0; }
      std::wstring s;
      if (c >= 0xDC00 && c < 0xE000 && high) { s = {high, c}; high = 0; } else s = std::wstring(1, c);
      if (c >= 0x20 && !(mods() & fn::kCtrl)) w->core->text({toUtf8(s), false});
      return 0;
    }
    case WM_IME_COMPOSITION: {
      if (lp & GCS_COMPSTR) {
        if (HIMC imc = ImmGetContext(h)) {
          LONG n = ImmGetCompositionStringW(imc, GCS_COMPSTR, nullptr, 0);
          std::wstring s(n / sizeof(wchar_t), L'\0');
          if (n > 0) ImmGetCompositionStringW(imc, GCS_COMPSTR, s.data(), n);
          ImmReleaseContext(h, imc);
          w->core->text({toUtf8(s), true});
        }
      }
      break;  // the committed text still arrives as WM_CHAR
    }
    case WM_IME_ENDCOMPOSITION: w->core->text({"", true}); break;
    case WM_COPYDATA: {  // a second Fortuan was started with a song (a double-click on a .421): it hands the path over and ends
      const COPYDATASTRUCT* c = (const COPYDATASTRUCT*)lp;
      if (!c || c->dwData != kSongHandOver || !c->lpData || c->cbData < sizeof(wchar_t) || !w || !w->core) return FALSE;
      const std::wstring path((const wchar_t*)c->lpData, c->cbData / sizeof(wchar_t));
      if (IsIconic(h)) ShowWindow(h, SW_RESTORE);
      SetForegroundWindow(h);
      w->core->openSong(toUtf8(path.c_str()));  // c_str: up to the first end mark
      return TRUE;
    }
    case WM_DROPFILES: {
      HDROP d = (HDROP)wp;
      UINT n = DragQueryFileW(d, 0xFFFFFFFF, nullptr, 0);
      std::vector<std::string> paths;
      for (UINT i = 0; i < n; ++i) {
        UINT len = DragQueryFileW(d, i, nullptr, 0);
        std::wstring p(len, L'\0');
        DragQueryFileW(d, i, p.data(), len + 1);
        paths.push_back(toUtf8(p));
      }
      POINT pt;
      DragQueryPoint(d, &pt);
      DragFinish(d);
      const float s = w->scale();
      w->core->filesDropped(paths, pt.x / s, pt.y / s);
      return 0;
    }
    case WM_INITMENUPOPUP: {  // the ticks and what is grey, just before a menu opens
      const HMENU sub = (HMENU)wp;
      for (int i = 0, n = GetMenuItemCount(sub); i < n; ++i) {
        const UINT id = GetMenuItemID(sub, i);
        if (id == (UINT)-1 || id < kCmdBase) continue;  // a submenu or a separator
        EnableMenuItem(sub, i, MF_BYPOSITION | (w->core->menuEnabled((fn::Command)(id - kCmdBase)) ? MF_ENABLED : MF_GRAYED));
        CheckMenuItem(sub, i, MF_BYPOSITION | (w->core->menuChecked((fn::Command)(id - kCmdBase)) ? MF_CHECKED : MF_UNCHECKED));
      }
      break;
    }
    case WM_COMMAND:
      if (LOWORD(wp) >= kCmdBase) {
        auto c = (fn::Command)(LOWORD(wp) - kCmdBase);
        w->core->command(c);
        return 0;
      }
      break;
    default: break;
  }
  return DefWindowProcW(h, msg, wp, lp);
}

// The song Windows hands over when a .421 is double-clicked or opened with Fortuan: the first argument that is not a
// switch and is a file. Empty when a check or a benchmark was asked for.
static std::wstring songArgument() {
  for (int i = 1; i < __argc; ++i) {
    const std::wstring a = __wargv[i];
    if (a.empty() || a[0] == L'-') return {};
    const DWORD at = GetFileAttributesW(a.c_str());
    if (at != INVALID_FILE_ATTRIBUTES && !(at & FILE_ATTRIBUTE_DIRECTORY)) return a;
  }
  return {};
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int show) {
  std::vector<std::string> a8;
  for (int i = 0; i < __argc; ++i) a8.push_back(toUtf8(__wargv[i]));
  std::vector<char*> av;
  for (auto& s : a8) av.push_back(s.data());
  av.push_back(nullptr);
  {  // task IAU: the new version is this same program: it says its version, and swaps the files once the old app is closed
    int code = 0;
    if (fn::frame::updateChild(__argc, av.data(), code)) return code;
  }
  #ifdef FN_ENGINE
  {  // task NUI13: the VST3 scan loads each plug-in bundle in a child process that is this same program
    int code = 0;
    if (fn::song::pluginScannerChild(__argc, av.data(), code)) return code;
  }
  #endif
  const std::wstring song = songArgument();
  if (!song.empty()) {  // Fortuan is open already: that one opens the song, so two copies never share the sound card
    if (const HWND other = FindWindowW(L"FortuanNative", nullptr)) {
      DWORD pid = 0;
      GetWindowThreadProcessId(other, &pid);
      AllowSetForegroundWindow(pid);
      COPYDATASTRUCT c{kSongHandOver, (DWORD)((song.size() + 1) * sizeof(wchar_t)), (void*)song.c_str()};
      DWORD_PTR took = 0;
      if (SendMessageTimeoutW(other, WM_COPYDATA, 0, (LPARAM)&c, SMTO_ABORTIFHUNG, 5000, &took) && took) return 0;
    }
  }
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  std::string selftest, selftestWindow, bench;
  bool benchTrace = false, benchQuit = false;
  for (int i = 1; i < __argc; ++i) {
    std::wstring a = __wargv[i];
    if (a == L"--bench-trace") benchTrace = true;  // task NBM: --bench light|normal|heavy|all [--bench-quit]
    if (a == L"--bench-quit") benchQuit = true;
    if (i + 1 >= __argc) continue;
    if (a == L"--selftest") selftest = toUtf8(__wargv[i + 1]);
    if (a == L"--selftest-window") selftestWindow = toUtf8(__wargv[i + 1]);
    if (a == L"--bench") bench = toUtf8(__wargv[i + 1]);
  }
  const bool haveGpu = gGpu.make();
  if (!selftest.empty()) {
    WinWindow host;
    host.ownSettings = selftest + "/settings";
    if (haveGpu) gGpu.openShaders(host.settingsDir());
    const int r = fn::runGpuSelftest(haveGpu ? gGpu.ctx.get() : nullptr, host, selftest);
    static Gpu again;  // the same once more with the shaders of the first run, as at the next start
    if (r || !haveGpu || !again.make()) return r;
    again.openShaders(host.settingsDir());
    std::printf("shader cache: %zu made, %d read back, %d built before the first frame\n", gGpu.shaders.size(), again.shaders.loaded(), again.warmed);
    if (!again.shaders.loaded()) return 1;
    return fn::runGpuSelftest(again.ctx.get(), host, selftest + "/again");
  }
  if (!haveGpu) {
    MessageBoxW(nullptr, L"Fortuan Native needs Direct3D 12.", L"Fortuan Native", MB_ICONERROR);
    return 1;
  }

  WNDCLASSEXW wc = {sizeof(wc)};
  wc.style = CS_DBLCLKS;
  wc.lpfnWndProc = wndProc;
  wc.hInstance = inst;
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
  wc.lpszClassName = L"FortuanNative";
  RegisterClassExW(&wc);

  static WinWindow ww;
  ww.selftestDir = selftestWindow;
  if (!selftestWindow.empty()) ww.ownSettings = selftestWindow + "/settings";
  ww.menuBar = buildMenuBar(fn::AppCore::menus());
  ww.buildMenu = buildMenuBar;
  const float s = GetDpiForSystem() / 96.f;
  RECT r = {0, 0, (LONG)(1280 * s), (LONG)(800 * s)};
  AdjustWindowRectExForDpi(&r, WS_OVERLAPPEDWINDOW & ~WS_CAPTION, FALSE, 0, GetDpiForSystem());
  const wchar_t* title = sizeof(FN_BUILD_NUMBER) > 1 ? L"Fortuan Native " L"" FN_DAW_VERSION L" (build " L"" FN_BUILD_NUMBER L")"
                                                     : L"Fortuan Native " L"" FN_DAW_VERSION;
  ww.hwnd = CreateWindowExW(0, wc.lpszClassName, title, WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                            r.right - r.left, r.bottom - r.top, nullptr, nullptr, inst, nullptr);
  if (!ww.hwnd || !ww.makeSwapChain()) {
    if (!selftestWindow.empty()) {  // CI: never block on a dialog
      std::ofstream(selftestWindow + "/window.json") << "{\"error\":\"" << (ww.hwnd ? "swap chain" : "window") << "\"}\n";
      return 1;
    }
    MessageBoxW(nullptr, L"Fortuan Native could not create its Direct3D window surface.", L"Fortuan Native", MB_ICONERROR);
    return 1;
  }
  gMain = &ww;
  #ifdef FN_ENGINE
  if (ww.selftestDir.empty()) fn::song::useThalamus();  // stage 6: 421Thalamus linked in-process (not in the GPU checks)
  #endif
  ww.installed = selftestWindow.empty() && bench.empty();
  if (const auto d = WinWindow::displays(); ww.installed && !d.empty()) {  // the self-tests and benchmarks measure a window of a known size
    ww.keepsPlace = true;
    ww.place = fn::placeFrom(fn::readPlace(ww.settingsDir()), d, 640 * s, 400 * s);
    const fn::Box& b = ww.place.box;
    SetWindowPos(ww.hwnd, nullptr, (int)b.x, (int)b.y, (int)b.w, (int)b.h, SWP_NOZORDER | SWP_NOACTIVATE);
    ww.resize();
  }
  gGpu.openShaders(ww.settingsDir());  // before AppCore: its crash guard sets the mark this looks for
  ww.core = std::make_unique<fn::AppCore>(ww);  // the window check (--selftest-window) measures the app as it opens
  ww.core->frame().relaunch = fn::frame::relaunchApp;
  ww.menusChanged();  // own keys
  ww.settingsDir();
  if (!bench.empty()) ww.core->bench().start(bench, benchTrace, benchQuit);
  if (!song.empty() && ww.installed) ww.core->openSong(toUtf8(song));
  DragAcceptFiles(ww.hwnd, TRUE);
  BOOL dark = TRUE;
  DwmSetWindowAttribute(ww.hwnd, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &dark, sizeof(dark));
  // the frame without its top, now that the window has its core
  SetWindowPos(ww.hwnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
  const bool wantFull = ww.installed && (ww.place.full || ww.core->frame().prefs.flag("general.fullScreen"));  // before showing: that writes the place
  ShowWindow(ww.hwnd, ww.place.max && (show == SW_SHOWNORMAL || show == SW_SHOWDEFAULT) ? SW_SHOWMAXIMIZED : show);
  // Ilja, 23 Dec 2026: full screen (F11 leaves it) only when the app was left in it, or always with the setting; not when opened minimized
  if (wantFull && !IsIconic(ww.hwnd)) ww.toggleFullScreen();
  UpdateWindow(ww.hwnd);

  // The frame clock: wait for the swap chain to accept a frame (display rate) only while the core has something to
  // draw; otherwise sleep until a message arrives. No timers, no busy loop.
  MSG msg;
  for (;;) {
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
      if (msg.message == WM_QUIT) {
        ww.core.reset();  // while everything it uses still exists, not in the order exit() picks
        ww.releaseBuffers();
        return (int)msg.wParam;
      }
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
    const bool need = ww.core->needsFrame(nowSec()) || !ww.selftestDir.empty();
    ww.wantFrame = false;
    if (!need) {
      ww.lastFrame = -1;
      ww.skipped = false;
      WaitMessage();
      continue;
    }
    if (!ww.core->frameDue(nowSec())) {  // Settings > Performance > Frame limit
      MsgWaitForMultipleObjectsEx(0, nullptr, 3, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
      continue;
    }
    if (ww.haveSlot) {  // the last turn presented nothing: one desktop refresh, then look again
      if (ww.skipped && FAILED(DwmFlush())) Sleep(8);
      ww.render();
      continue;
    }
    DWORD res = MsgWaitForMultipleObjectsEx(1, &ww.waitable, 1000, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
    if (res == WAIT_OBJECT_0) {
      ww.haveSlot = true;
      ww.render();
    }
  }
}
