// Fortuan Native: the other end of a sign-in in the web browser: one port of this computer (127.0.0.1 only, picked by the
// system) that waits for the browser to come back with the code.
#pragma once
#include <functional>
#include <string>

namespace fn::splice {

class Loopback {
 public:
  Loopback();
  ~Loopback();
  Loopback(const Loopback&) = delete;
  Loopback& operator=(const Loopback&) = delete;
  int port() const { return fPort; }  // 0 = no port could be opened
  // waits for GET /callback?...; returns what stands behind the "?", "" = given up (stop, or the time is over)
  std::string wait(double seconds, const std::function<bool()>& stop);

 private:
  long long fSock = -1;
  int fPort = 0;
  bool fUp = false;
};

std::string queryValue(const std::string& query, const std::string& name);  // decoded
std::string urlEncode(const std::string& s);

}  // namespace fn::splice
