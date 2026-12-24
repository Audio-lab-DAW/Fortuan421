// Fortuan Native: see loopback.h.
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include "splice/loopback.h"

#include <algorithm>
#include <chrono>
#include <cstring>

namespace fn::splice {
namespace {
#ifdef _WIN32
using Sock = SOCKET;
void shut(long long s) { closesocket((SOCKET)s); }
#else
using Sock = int;
void shut(long long s) { ::close((int)s); }
#endif

bool readable(long long s, int ms) {
  fd_set f;
  FD_ZERO(&f);
  FD_SET((Sock)s, &f);
  timeval t{ms / 1000, (ms % 1000) * 1000};
  return ::select((int)s + 1, &f, nullptr, nullptr, &t) > 0;
}
int hex(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
}  // namespace

std::string urlEncode(const std::string& s) {
  static const char* x = "0123456789ABCDEF";
  std::string o;
  for (unsigned char c : s) {
    if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '-' || c == '.' || c == '_' || c == '~') o += (char)c;
    else { o += '%'; o += x[c >> 4]; o += x[c & 15]; }
  }
  return o;
}

std::string queryValue(const std::string& q, const std::string& name) {
  size_t i = 0;
  while (i <= q.size()) {
    const size_t e = std::min(q.find('&', i), q.size()), eq = q.find('=', i);
    if (eq != std::string::npos && eq < e && q.compare(i, eq - i, name) == 0 && eq - i == name.size()) {
      std::string o;
      for (size_t k = eq + 1; k < e; ++k) {
        if (q[k] == '+') o += ' ';
        else if (q[k] == '%' && k + 2 < e && hex(q[k + 1]) >= 0 && hex(q[k + 2]) >= 0) { o += (char)(hex(q[k + 1]) * 16 + hex(q[k + 2])); k += 2; }
        else o += q[k];
      }
      return o;
    }
    i = e + 1;
  }
  return "";
}

Loopback::Loopback() {
#ifdef _WIN32
  WSADATA w;
  fUp = WSAStartup(MAKEWORD(2, 2), &w) == 0;
  if (!fUp) return;
#endif
  const Sock s = ::socket(AF_INET, SOCK_STREAM, 0);
#ifdef _WIN32
  if (s == INVALID_SOCKET) return;
#else
  if (s < 0) return;
#endif
  sockaddr_in a{};
  a.sin_family = AF_INET;
  a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  a.sin_port = 0;
  socklen_t n = sizeof a;
  if (::bind(s, (sockaddr*)&a, sizeof a) != 0 || ::listen(s, 8) != 0 || ::getsockname(s, (sockaddr*)&a, &n) != 0) { shut((long long)s); return; }
  fSock = (long long)s;
  fPort = ntohs(a.sin_port);
}

Loopback::~Loopback() {
  if (fPort) shut(fSock);
#ifdef _WIN32
  if (fUp) WSACleanup();
#endif
}

std::string Loopback::wait(double seconds, const std::function<bool()>& stop) {
  if (!fPort) return "";
  const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds((long long)(seconds * 1000));
  while (std::chrono::steady_clock::now() < end && !stop()) {
    if (!readable(fSock, 200)) continue;
    const Sock c = ::accept((Sock)fSock, nullptr, nullptr);
#ifdef _WIN32
    if (c == INVALID_SOCKET) continue;
#else
    if (c < 0) continue;
#endif
#ifdef SO_NOSIGPIPE
    int one = 1;
    ::setsockopt(c, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
#endif
    std::string req;
    char b[2048];
    // a browser may open a connection and say nothing on it: a second, then the next one
    while (req.size() < 16384 && req.find("\r\n") == std::string::npos && readable((long long)c, 1000)) {
      const int n = (int)::recv(c, b, sizeof b, 0);
      if (n <= 0) break;
      req.append(b, (size_t)n);
    }
    std::string query;
    const std::string want = "GET /callback?";
    if (req.compare(0, want.size(), want) == 0) query = req.substr(want.size(), req.find_first_of(" \r", want.size()) - want.size());
    const bool good = !queryValue(query, "code").empty();
    const std::string page = query.empty() ? "Nothing here."
        : "<!doctype html><meta charset=utf-8><title>Fortuan</title><body style=\"font:16px system-ui;background:#161618;color:#e4e4e6;display:grid;place-items:center;height:90vh\"><p>" +
              std::string(good ? "You can close this page and go back to Fortuan." : "Splice did not sign you in. Go back to Fortuan and try again.") + "</p>";
    const std::string head = std::string("HTTP/1.1 ") + (query.empty() ? "404 Not Found" : "200 OK") + "\r\nContent-Type: text/html; charset=utf-8\r\nCache-Control: no-store\r\nConnection: close\r\nContent-Length: " +
                             std::to_string(page.size()) + "\r\n\r\n" + page;
#ifdef MSG_NOSIGNAL
    ::send(c, head.data(), head.size(), MSG_NOSIGNAL);
#else
    ::send(c, head.data(), (int)head.size(), 0);
#endif
    shut((long long)c);
    if (!query.empty()) return query;
  }
  return "";
}

}  // namespace fn::splice
