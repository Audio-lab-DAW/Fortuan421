/* task PF P7 test (for: task H37): loads pf-thumb.dll without registering it, asks for a 256 px thumbnail of a .421 and writes it as a BMP.
   test_thumb.exe pf-thumb.dll song.421 out.bmp  -> exit 0 and "ok <w>x<h> <non-blank pixels>" */
#include <windows.h>
#include <shlwapi.h>
#include <thumbcache.h>
#include <cstdio>
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "ole32.lib")
static const CLSID C = {0x6f3a2c11, 0x4d2b, 0x4e5a, {0x9c, 0x21, 0x42, 0x1f, 0x0a, 0x7d, 0x42, 0x11}};
typedef HRESULT(STDAPICALLTYPE *GCO)(REFCLSID, REFIID, void **);
int wmain(int argc, wchar_t **argv) {
  if (argc < 4) return 2; CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  HMODULE m = LoadLibraryW(argv[1]); if (!m) { printf("load failed %lu\n", GetLastError()); return 3; }
  GCO g = (GCO)GetProcAddress(m, "DllGetClassObject"); IClassFactory *f = nullptr;
  if (!g || FAILED(g(C, IID_IClassFactory, (void **)&f))) { printf("no factory\n"); return 4; }
  IInitializeWithStream *iw = nullptr; if (FAILED(f->CreateInstance(nullptr, __uuidof(IInitializeWithStream), (void **)&iw))) { printf("no instance\n"); return 5; }
  IStream *s = nullptr; if (FAILED(SHCreateStreamOnFileEx(argv[2], STGM_READ | STGM_SHARE_DENY_NONE, 0, FALSE, nullptr, &s))) { printf("no file\n"); return 6; }
  iw->Initialize(s, STGM_READ); IThumbnailProvider *tp = nullptr; iw->QueryInterface(__uuidof(IThumbnailProvider), (void **)&tp);
  HBITMAP bm = nullptr; WTS_ALPHATYPE a; HRESULT hr = tp->GetThumbnail(256, &bm, &a);
  if (FAILED(hr) || !bm) { printf("no thumbnail 0x%08lx\n", (unsigned long)hr); return 7; }
  DIBSECTION ds; GetObjectW(bm, sizeof ds, &ds); int w = ds.dsBm.bmWidth, h = ds.dsBm.bmHeight; const unsigned char *px = (const unsigned char *)ds.dsBm.bmBits;
  long nb = 0; for (long i = 0; i < (long)w * h; i++) if (px[i * 4 + 3] && (px[i * 4] | px[i * 4 + 1] | px[i * 4 + 2])) nb++;
  FILE *o = _wfopen(argv[3], L"wb"); if (o) { BITMAPFILEHEADER fh = {}; BITMAPINFOHEADER ih = {}; ih.biSize = sizeof ih; ih.biWidth = w; ih.biHeight = -h; ih.biPlanes = 1; ih.biBitCount = 32;
    fh.bfType = 0x4d42; fh.bfOffBits = sizeof fh + sizeof ih; fh.bfSize = fh.bfOffBits + w * h * 4; fwrite(&fh, sizeof fh, 1, o); fwrite(&ih, sizeof ih, 1, o); fwrite(px, 4, (size_t)w * h, o); fclose(o); }
  printf("ok %dx%d %ld\n", w, h, nb);
  // a file that is not a song must fail cleanly
  IInitializeWithStream *iw2 = nullptr; f->CreateInstance(nullptr, __uuidof(IInitializeWithStream), (void **)&iw2); IStream *s2 = SHCreateMemStream((const BYTE *)"PK\3\4not a song at all, just text..........", 44);
  iw2->Initialize(s2, STGM_READ); IThumbnailProvider *tp2 = nullptr; iw2->QueryInterface(__uuidof(IThumbnailProvider), (void **)&tp2); HBITMAP b2 = nullptr;
  hr = tp2->GetThumbnail(256, &b2, &a); printf("not a song: %s\n", FAILED(hr) && !b2 ? "refused" : "WRONG");
  return (nb > 1000 && FAILED(hr)) ? 0 : 8;
}
