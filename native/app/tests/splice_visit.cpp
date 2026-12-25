// Fortuan Native: the web browser's part in splice_test.cpp. A file of its own, because Windows' headers rename things that
// the app's headers use.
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
#include <sys/socket.h>
#include <unistd.h>
#endif
#include <string>

// one GET to this computer, as the web browser makes it when the sign-in page sends it back
void visit(int port, const std::string& path) {
#ifdef _WIN32
  WSADATA w;
  WSAStartup(MAKEWORD(2, 2), &w);
#endif
  auto s = socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in a{};
  a.sin_family = AF_INET;
  a.sin_port = htons((unsigned short)port);
  inet_pton(AF_INET, "127.0.0.1", &a.sin_addr);
  if (connect(s, (sockaddr*)&a, sizeof a) == 0) {
    const std::string q = "GET " + path + " HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n";
    send(s, q.data(), (int)q.size(), 0);
    char b[4096];
    while (recv(s, b, sizeof b, 0) > 0) {}
  }
#ifdef _WIN32
  closesocket(s);
#else
  close(s);
#endif
}
