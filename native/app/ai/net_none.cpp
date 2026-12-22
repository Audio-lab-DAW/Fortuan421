// Fortuan Native (task NUI stage 15): builds without a network layer (headless tests, Linux, the browser build).
#include "ai/net.h"

namespace fn::ai {
std::unique_ptr<Http> makePlatformHttp() { return testHttp ? testHttp() : nullptr; }
std::unique_ptr<KeyStore> makePlatformKeyStore() { return std::make_unique<MemoryKeyStore>(); }
}  // namespace fn::ai
