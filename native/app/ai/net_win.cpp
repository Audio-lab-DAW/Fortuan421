// Fortuan Native (task NUI stage 15): HTTP through WinHTTP and API keys in the Windows Credential Manager
// (targets "Fortuan Native Assistant/<account>"). Called from worker threads.
#include "ai/net.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincred.h>
#include <winhttp.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>

namespace fn::ai {
namespace {

std::wstring wide(const std::string& s) {
  if (s.empty()) return {};
  int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
  std::wstring w(n, 0);
  MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
  return w;
}

struct H {
  HINTERNET h = nullptr;
  ~H() { if (h) WinHttpCloseHandle(h); }
};

// Opens the request and sends it; returns the status (0 = failed, err set). sink(bytes, n, total) gets the body.
int run(const HttpRequest& r, const std::function<bool(const char*, size_t, int64_t)>& sink, std::string& err,
        std::vector<std::pair<std::string, std::string>>* headers = nullptr) {
  std::wstring url = wide(r.url);
  URL_COMPONENTS u{};
  u.dwStructSize = sizeof(u);
  wchar_t host[256] = {}, path[4096] = {};
  u.lpszHostName = host; u.dwHostNameLength = 256;
  u.lpszUrlPath = path; u.dwUrlPathLength = 4096;
  wchar_t extra[4096] = {};
  u.lpszExtraInfo = extra; u.dwExtraInfoLength = 4096;
  if (!WinHttpCrackUrl(url.c_str(), 0, 0, &u)) { err = "bad address"; return 0; }
  H ses{WinHttpOpen(L"Fortuan Native", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0)};
  if (!ses.h) { err = "network not available"; return 0; }
  int to = (int)(r.timeoutS * 1000);
  WinHttpSetTimeouts(ses.h, to, to, to, to);
  H con{WinHttpConnect(ses.h, host, u.nPort, 0)};
  if (!con.h) { err = "could not connect"; return 0; }
  std::wstring obj = std::wstring(path) + extra;
  H req{WinHttpOpenRequest(con.h, wide(r.method).c_str(), obj.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                           u.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0)};
  if (!req.h) { err = "could not open the request"; return 0; }
  DWORD redir = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
  WinHttpSetOption(req.h, WINHTTP_OPTION_REDIRECT_POLICY, &redir, sizeof(redir));
  std::wstring hdr;
  for (auto& h : r.headers) hdr += wide(h.first) + L": " + wide(h.second) + L"\r\n";
  if (!WinHttpSendRequest(req.h, hdr.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : hdr.c_str(), (DWORD)-1L,
                          r.body.empty() ? WINHTTP_NO_REQUEST_DATA : (LPVOID)r.body.data(), (DWORD)r.body.size(),
                          (DWORD)r.body.size(), 0) ||
      !WinHttpReceiveResponse(req.h, nullptr)) {
    err = "no answer (" + std::to_string(GetLastError()) + ")";
    return 0;
  }
  DWORD status = 0, sz = sizeof(status);
  WinHttpQueryHeaders(req.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &sz,
                      WINHTTP_NO_HEADER_INDEX);
  if (headers) {  // "Name: value" lines after the status line
    DWORD n = 0;
    WinHttpQueryHeaders(req.h, WINHTTP_QUERY_RAW_HEADERS_CRLF, WINHTTP_HEADER_NAME_BY_INDEX, WINHTTP_NO_OUTPUT_BUFFER, &n, WINHTTP_NO_HEADER_INDEX);
    std::wstring raw(n / sizeof(wchar_t) + 1, 0);
    if (n && WinHttpQueryHeaders(req.h, WINHTTP_QUERY_RAW_HEADERS_CRLF, WINHTTP_HEADER_NAME_BY_INDEX, raw.data(), &n, WINHTTP_NO_HEADER_INDEX)) {
      std::string t;
      for (wchar_t c : raw) if (c) t += (char)c;  // header text is plain ASCII
      for (size_t i = 0; i < t.size();) {
        const size_t e = (std::min)(t.find("\r\n", i), t.size()), c = t.find(": ", i);
        if (c != std::string::npos && c < e) headers->push_back({t.substr(i, c - i), t.substr(c + 2, e - c - 2)});
        i = e + 2;
      }
    }
  }
  wchar_t lenBuf[32] = {};
  DWORD lsz = sizeof(lenBuf);
  int64_t total = -1;
  if (WinHttpQueryHeaders(req.h, WINHTTP_QUERY_CONTENT_LENGTH, WINHTTP_HEADER_NAME_BY_INDEX, lenBuf, &lsz, WINHTTP_NO_HEADER_INDEX))
    total = _wtoi64(lenBuf);
  std::vector<char> b(1 << 16);
  for (;;) {
    DWORD got = 0;
    if (!WinHttpReadData(req.h, b.data(), (DWORD)b.size(), &got)) { err = "the download broke off"; return 0; }
    if (!got) break;
    if (!sink(b.data(), got, total)) { err = "could not write"; return 0; }
  }
  return (int)status;
}

class WinHttp : public Http {
 public:
  HttpResponse send(const HttpRequest& r) override {
    HttpResponse out;
    out.status = run(r, [&](const char* p, size_t n, int64_t) { out.body.append(p, n); return !stop; }, out.err, &out.headers);
    return out;
  }
  HttpResponse download(const std::string& url, const std::string& path,
                        const std::function<void(int64_t, int64_t)>& progress) override {
    HttpResponse out;
    const std::string part = path + ".part";
    FILE* f = _wfopen(wide(part).c_str(), L"wb");
    if (!f) { out.err = "could not write " + part; return out; }
    int64_t got = 0;
    HttpRequest r;
    r.url = url;
    r.timeoutS = 30;  // of silence, not of the whole download
    out.status = run(r, [&](const char* p, size_t n, int64_t total) {
      got += (int64_t)n;
      if (progress) progress(got, total);
      return !stop && std::fwrite(p, 1, n, f) == n;
    }, out.err);
    std::fclose(f);
    std::error_code ec;
    if (out.status / 100 == 2) {
      std::filesystem::rename(std::filesystem::u8path(part), std::filesystem::u8path(path), ec);
      if (ec) { out.status = 0; out.err = ec.message(); }
    } else {
      std::filesystem::remove(std::filesystem::u8path(part), ec);
    }
    return out;
  }
};

class WinKeys : public KeyStore {
 public:
  std::string where() const override { return "Windows Credential Manager"; }
  static std::wstring target(const std::string& a) { return wide("Fortuan Native Assistant/" + a); }
  std::string get(const std::string& a) override {
    PCREDENTIALW c = nullptr;
    if (!CredReadW(target(a).c_str(), CRED_TYPE_GENERIC, 0, &c)) return {};
    std::string s((const char*)c->CredentialBlob, c->CredentialBlobSize);
    CredFree(c);
    return s;
  }
  bool set(const std::string& a, const std::string& s) override {
    std::wstring t = target(a), user = wide(a);
    CREDENTIALW c{};
    c.Type = CRED_TYPE_GENERIC;
    c.TargetName = t.data();
    c.CredentialBlobSize = (DWORD)s.size();
    c.CredentialBlob = (LPBYTE)s.data();
    c.Persist = CRED_PERSIST_LOCAL_MACHINE;
    c.UserName = user.data();
    return CredWriteW(&c, 0) != FALSE;
  }
  bool remove(const std::string& a) override { return CredDeleteW(target(a).c_str(), CRED_TYPE_GENERIC, 0) != FALSE; }
};

}  // namespace

std::unique_ptr<Http> makePlatformHttp() { return std::make_unique<WinHttp>(); }
std::unique_ptr<KeyStore> makePlatformKeyStore() { return std::make_unique<WinKeys>(); }

}  // namespace fn::ai
