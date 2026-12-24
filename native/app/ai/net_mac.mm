// Fortuan Native (task NUI stage 15): HTTP through NSURLSession and API keys in the macOS Keychain (service
// "Fortuan Native Assistant"; the Electron app keeps its own "Fortuan 4:2:1 Assistant" entries). Called from worker threads.
#import <Foundation/Foundation.h>
#import <Security/Security.h>

#include "ai/net.h"

namespace fn::ai {
namespace {

NSString* ns(const std::string& s) { return [[NSString alloc] initWithBytes:s.data() length:s.size() encoding:NSUTF8StringEncoding]; }

class MacHttp : public Http {
 public:
  HttpResponse send(const HttpRequest& r) override {
    HttpResponse out;
    @autoreleasepool {
      NSMutableURLRequest* q = [NSMutableURLRequest requestWithURL:[NSURL URLWithString:ns(r.url)]];
      q.HTTPMethod = ns(r.method);
      q.timeoutInterval = r.timeoutS;
      for (auto& h : r.headers) [q setValue:ns(h.second) forHTTPHeaderField:ns(h.first)];
      if (!r.body.empty()) q.HTTPBody = [NSData dataWithBytes:r.body.data() length:r.body.size()];
      dispatch_semaphore_t sem = dispatch_semaphore_create(0);
      __block HttpResponse* res = &out;
      NSURLSessionDataTask* t = [[NSURLSession sharedSession]
          dataTaskWithRequest:q
            completionHandler:^(NSData* data, NSURLResponse* resp, NSError* err) {
              if (err) res->err = err.localizedDescription.UTF8String ?: "network error";
              if ([resp isKindOfClass:[NSHTTPURLResponse class]]) {
                res->status = (int)((NSHTTPURLResponse*)resp).statusCode;
                [((NSHTTPURLResponse*)resp).allHeaderFields enumerateKeysAndObjectsUsingBlock:^(id k, id v, BOOL*) {
                  if ([k isKindOfClass:[NSString class]] && [v isKindOfClass:[NSString class]]) res->headers.push_back({((NSString*)k).UTF8String ?: "", ((NSString*)v).UTF8String ?: ""});
                }];
              }
              if (data) res->body.assign((const char*)data.bytes, data.length);
              dispatch_semaphore_signal(sem);
            }];
      [t resume];
      while (dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 100 * NSEC_PER_MSEC)) != 0)
        if (stop) [t cancel];  // the completion handler still runs and ends the wait
    }
    return out;
  }
  HttpResponse download(const std::string& url, const std::string& path,
                        const std::function<void(int64_t, int64_t)>& progress) override {
    HttpResponse out;
    @autoreleasepool {
      NSURLRequest* q = [NSURLRequest requestWithURL:[NSURL URLWithString:ns(url)]
                                         cachePolicy:NSURLRequestReloadIgnoringLocalCacheData timeoutInterval:3600];
      dispatch_semaphore_t sem = dispatch_semaphore_create(0);
      __block HttpResponse* res = &out;
      std::string dst = path;
      NSURLSessionDownloadTask* t = [[NSURLSession sharedSession]
          downloadTaskWithRequest:q
                completionHandler:^(NSURL* loc, NSURLResponse* resp, NSError* err) {
                  if (err) res->err = err.localizedDescription.UTF8String ?: "network error";
                  if ([resp isKindOfClass:[NSHTTPURLResponse class]]) res->status = (int)((NSHTTPURLResponse*)resp).statusCode;
                  if (loc && res->status / 100 == 2) {
                    NSURL* to = [NSURL fileURLWithPath:ns(dst)];
                    [[NSFileManager defaultManager] removeItemAtURL:to error:nil];
                    NSError* e2 = nil;
                    if (![[NSFileManager defaultManager] moveItemAtURL:loc toURL:to error:&e2]) {
                      res->status = 0;
                      res->err = e2.localizedDescription.UTF8String ?: "could not save the download";
                    }
                  }
                  dispatch_semaphore_signal(sem);
                }];
      [t resume];
      // progress while it runs: the task's own counters, read every 0.3 s on this (worker) thread
      while (dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 300 * NSEC_PER_MSEC)) != 0)
        if (stop) [t cancel];
        else if (progress) progress(t.countOfBytesReceived, t.countOfBytesExpectedToReceive);
    }
    return out;
  }
};

#ifdef FN_PREVIEW
NSString* const kService = @"Fortuan Preview Assistant";
#else
NSString* const kService = @"Fortuan Native Assistant";
#endif

class MacKeys : public KeyStore {
 public:
  std::string where() const override { return "your Mac's Keychain"; }
  std::string get(const std::string& a) override {
    NSDictionary* q = @{(id)kSecClass : (id)kSecClassGenericPassword, (id)kSecAttrService : kService,
                        (id)kSecAttrAccount : ns(a), (id)kSecReturnData : @YES, (id)kSecMatchLimit : (id)kSecMatchLimitOne};
    CFTypeRef r = nullptr;
    if (SecItemCopyMatching((__bridge CFDictionaryRef)q, &r) != errSecSuccess || !r) return {};
    NSData* d = (__bridge_transfer NSData*)r;
    return std::string((const char*)d.bytes, d.length);
  }
  bool set(const std::string& a, const std::string& s) override {
    remove(a);
    NSDictionary* q = @{(id)kSecClass : (id)kSecClassGenericPassword, (id)kSecAttrService : kService,
                        (id)kSecAttrAccount : ns(a), (id)kSecValueData : [NSData dataWithBytes:s.data() length:s.size()]};
    return SecItemAdd((__bridge CFDictionaryRef)q, nullptr) == errSecSuccess;
  }
  bool remove(const std::string& a) override {
    NSDictionary* q = @{(id)kSecClass : (id)kSecClassGenericPassword, (id)kSecAttrService : kService, (id)kSecAttrAccount : ns(a)};
    return SecItemDelete((__bridge CFDictionaryRef)q) == errSecSuccess;
  }
};

}  // namespace

std::unique_ptr<Http> makePlatformHttp() { return std::make_unique<MacHttp>(); }
std::unique_ptr<KeyStore> makePlatformKeyStore() { return std::make_unique<MacKeys>(); }

}  // namespace fn::ai
