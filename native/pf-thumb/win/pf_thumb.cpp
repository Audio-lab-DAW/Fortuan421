/* task PF P7 (H37, lane O): the Windows Explorer thumbnail of a Fortuan 4:2:1 song (.421).
   An IThumbnailProvider with IInitializeWithStream: reads the first 1 MB of the file, finds preview/icon.png with pf_find (../pf_zip.h),
   decodes it with WIC and hands Explorer a 32-bit bitmap of the size it asked for. It knows nothing else of the song. Explorer runs it in its
   own surrogate process (no DisableProcessIsolation). Registered per user by the installer (desktop/build/installer.nsh), never by itself:
   DllRegisterServer is still there for a hand test (regsvr32 writes HKCU only). Built by .github/workflows (cl /LD), no other library. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlwapi.h>
#include <thumbcache.h>
#include <wincodec.h>
#include <new>
#include "../pf_zip.h"
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "advapi32.lib")

// {6F3A2C11-4D2B-4E5A-9C21-421F0A7D4211}
static const CLSID CLSID_PfThumb = {0x6f3a2c11, 0x4d2b, 0x4e5a, {0x9c, 0x21, 0x42, 0x1f, 0x0a, 0x7d, 0x42, 0x11}};
static const wchar_t *CLSID_STR = L"{6F3A2C11-4D2B-4E5A-9C21-421F0A7D4211}";
static const wchar_t *THUMB_IID = L"{E357FCCD-A995-4576-B01F-234630154E96}";
static long g_refs = 0;
static HMODULE g_mod = nullptr;
static const ULONG PF_READ = 1 << 20;

class PfThumb : public IThumbnailProvider, public IInitializeWithStream {
  long ref = 1; IStream *st = nullptr;
public:
  PfThumb() { InterlockedIncrement(&g_refs); }
  virtual ~PfThumb() { if (st) st->Release(); InterlockedDecrement(&g_refs); }
  IFACEMETHODIMP QueryInterface(REFIID r, void **p) override {
    if (!p) return E_POINTER; *p = nullptr;
    if (r == IID_IUnknown || r == __uuidof(IThumbnailProvider)) *p = static_cast<IThumbnailProvider *>(this);
    else if (r == __uuidof(IInitializeWithStream)) *p = static_cast<IInitializeWithStream *>(this);
    else return E_NOINTERFACE;
    AddRef(); return S_OK;
  }
  IFACEMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&ref); }
  IFACEMETHODIMP_(ULONG) Release() override { long r = InterlockedDecrement(&ref); if (!r) delete this; return r; }
  IFACEMETHODIMP Initialize(IStream *s, DWORD) override { if (st) return HRESULT_FROM_WIN32(ERROR_ALREADY_INITIALIZED); if (!s) return E_INVALIDARG; st = s; st->AddRef(); return S_OK; }
  IFACEMETHODIMP GetThumbnail(UINT cx, HBITMAP *out, WTS_ALPHATYPE *alpha) override {
    if (!out || !alpha || !st) return E_INVALIDARG; *out = nullptr; *alpha = WTSAT_ARGB;
    if (cx < 1) cx = 1; if (cx > 2048) cx = 2048;
    unsigned char *b = (unsigned char *)HeapAlloc(GetProcessHeap(), 0, PF_READ); if (!b) return E_OUTOFMEMORY;
    ULONG got = 0, n = 0; HRESULT hr = S_OK;
    while (n < PF_READ) { hr = st->Read(b + n, PF_READ - n, &got); if (FAILED(hr) || !got) break; n += got; }
    size_t off = 0, len = 0;
    if (!pf_find(b, n, "preview/icon.png", &off, &len)) { HeapFree(GetProcessHeap(), 0, b); return E_FAIL; }
    hr = decode(b + off, (UINT)len, cx, out);
    HeapFree(GetProcessHeap(), 0, b); return hr;
  }
  static HRESULT decode(const unsigned char *png, UINT len, UINT cx, HBITMAP *out) {
    IWICImagingFactory *f = nullptr; IWICStream *ws = nullptr; IWICBitmapDecoder *d = nullptr; IWICBitmapFrameDecode *fr = nullptr;
    IWICBitmapScaler *sc = nullptr; IWICFormatConverter *cv = nullptr; HRESULT hr;
    hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f));
    if (SUCCEEDED(hr)) hr = f->CreateStream(&ws);
    if (SUCCEEDED(hr)) hr = ws->InitializeFromMemory((BYTE *)png, len);
    if (SUCCEEDED(hr)) hr = f->CreateDecoderFromStream(ws, &GUID_ContainerFormatPng, WICDecodeMetadataCacheOnDemand, &d);
    if (SUCCEEDED(hr)) hr = d->GetFrame(0, &fr);
    UINT w = 0, h = 0; if (SUCCEEDED(hr)) hr = fr->GetSize(&w, &h);
    if (SUCCEEDED(hr) && (!w || !h || w > 4096 || h > 4096)) hr = E_FAIL;
    UINT tw = cx, th = cx;
    if (SUCCEEDED(hr)) { if (w >= h) th = max(1u, (UINT)((unsigned long long)cx * h / w)); else tw = max(1u, (UINT)((unsigned long long)cx * w / h)); }
    if (SUCCEEDED(hr)) hr = f->CreateBitmapScaler(&sc);
    if (SUCCEEDED(hr)) hr = sc->Initialize(fr, tw, th, WICBitmapInterpolationModeFant);
    if (SUCCEEDED(hr)) hr = f->CreateFormatConverter(&cv);
    if (SUCCEEDED(hr)) hr = cv->Initialize(sc, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom);
    if (SUCCEEDED(hr)) {
      BITMAPINFO bi = {}; bi.bmiHeader.biSize = sizeof(bi.bmiHeader); bi.bmiHeader.biWidth = (LONG)tw; bi.bmiHeader.biHeight = -(LONG)th;
      bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
      void *bits = nullptr; HBITMAP bm = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
      if (!bm) hr = E_OUTOFMEMORY;
      else { hr = cv->CopyPixels(nullptr, tw * 4, tw * 4 * th, (BYTE *)bits); if (SUCCEEDED(hr)) *out = bm; else DeleteObject(bm); }
    }
    if (cv) cv->Release(); if (sc) sc->Release(); if (fr) fr->Release(); if (d) d->Release(); if (ws) ws->Release(); if (f) f->Release();
    return hr;
  }
};

class PfFactory : public IClassFactory {
public:
  IFACEMETHODIMP QueryInterface(REFIID r, void **p) override {
    if (!p) return E_POINTER; if (r == IID_IUnknown || r == IID_IClassFactory) { *p = static_cast<IClassFactory *>(this); AddRef(); return S_OK; }
    *p = nullptr; return E_NOINTERFACE;
  }
  IFACEMETHODIMP_(ULONG) AddRef() override { InterlockedIncrement(&g_refs); return 2; }
  IFACEMETHODIMP_(ULONG) Release() override { InterlockedDecrement(&g_refs); return 1; }
  IFACEMETHODIMP CreateInstance(IUnknown *outer, REFIID r, void **p) override {
    if (!p) return E_POINTER; *p = nullptr; if (outer) return CLASS_E_NOAGGREGATION;
    PfThumb *t = new (std::nothrow) PfThumb(); if (!t) return E_OUTOFMEMORY;
    HRESULT hr = t->QueryInterface(r, p); t->Release(); return hr;
  }
  IFACEMETHODIMP LockServer(BOOL l) override { if (l) InterlockedIncrement(&g_refs); else InterlockedDecrement(&g_refs); return S_OK; }
};
static PfFactory g_factory;

extern "C" BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) { if (why == DLL_PROCESS_ATTACH) { g_mod = h; DisableThreadLibraryCalls(h); } return TRUE; }
STDAPI DllGetClassObject(REFCLSID c, REFIID r, void **p) { if (c != CLSID_PfThumb) return CLASS_E_CLASSNOTAVAILABLE; return g_factory.QueryInterface(r, p); }
STDAPI DllCanUnloadNow() { return g_refs ? S_FALSE : S_OK; }
static LONG setKey(const wchar_t *k, const wchar_t *name, const wchar_t *v) {
  HKEY h; LONG e = RegCreateKeyExW(HKEY_CURRENT_USER, k, 0, nullptr, 0, KEY_WRITE, nullptr, &h, nullptr); if (e) return e;
  e = RegSetValueExW(h, name, 0, REG_SZ, (const BYTE *)v, (DWORD)((wcslen(v) + 1) * sizeof(wchar_t))); RegCloseKey(h); return e;
}
STDAPI DllRegisterServer() {
  wchar_t path[MAX_PATH], k[300]; if (!GetModuleFileNameW(g_mod, path, MAX_PATH)) return HRESULT_FROM_WIN32(GetLastError());
  wsprintfW(k, L"Software\\Classes\\CLSID\\%s", CLSID_STR); if (setKey(k, nullptr, L"Fortuan 4:2:1 song thumbnail")) return SELFREG_E_CLASS;
  wsprintfW(k, L"Software\\Classes\\CLSID\\%s\\InprocServer32", CLSID_STR); if (setKey(k, nullptr, path) || setKey(k, L"ThreadingModel", L"Apartment")) return SELFREG_E_CLASS;
  wsprintfW(k, L"Software\\Classes\\.421\\ShellEx\\%s", THUMB_IID); if (setKey(k, nullptr, CLSID_STR)) return SELFREG_E_CLASS;
  SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr); return S_OK;
}
STDAPI DllUnregisterServer() {
  wchar_t k[300];
  wsprintfW(k, L"Software\\Classes\\.421\\ShellEx\\%s", THUMB_IID); RegDeleteTreeW(HKEY_CURRENT_USER, k);
  wsprintfW(k, L"Software\\Classes\\CLSID\\%s", CLSID_STR); RegDeleteTreeW(HKEY_CURRENT_USER, k);
  SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr); return S_OK;
}
