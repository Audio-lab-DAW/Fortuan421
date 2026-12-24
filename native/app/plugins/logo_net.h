// Fortuan Native: the makers' logos from the web, and a newer list of well-known plug-ins (Ilja, 24 Dec 2026: "a system that
// is able to look online while scanning to find and match images to the VSTs").
// For a maker of the list (plugins/plug_catalog.txt) whose plug-ins are installed, the icon of the maker's own web site is
// fetched once and kept in <settings>/plug-pics/makers/: the Browser shows it beside the mark of what the plug-in does. The
// list itself is looked for on GitHub once a week. On unless the user switches it off (Settings > Plug-ins, "Look online for
// makers' logos"; Ilja, 24 Dec 2026: on by standard); switched off, only what was kept is read. A plug-in can not make the app ask an address: the sites are the
// list's. Nothing about the user or the plug-ins is sent, each site only sees a plain request (PRIVACY.md).
// One thread that ends when it is done; what it found waits for take() on the UI thread.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "ai/net.h"
#include "include/core/SkImage.h"

namespace fn::plug {

struct LogoWant { std::string key, site; };  // dev::PlugMaker::key and ::site
struct LogoGot { std::string key; sk_sp<SkImage> logo; };

class LogoNet {
 public:
  using MakeHttp = std::function<std::unique_ptr<ai::Http>()>;
  LogoNet(std::string dir, std::function<void()> wake, MakeHttp http = {});  // dir: <settings>/plug-pics; http: tests
  ~LogoNet();
  // the makers of the installed plug-ins. online false: only kept logos are read. number: of the list in use
  void look(std::vector<LogoWant> makers, bool online, int number);
  std::vector<LogoGot> take();   // UI thread
  std::string takeList();        // UI thread: a list with a higher number than the one in use ("" = none)
  int kept() const;              // logos on disk that were given out
  bool wait(double seconds);     // tests: until it is done

 private:
  struct Shared;
  std::shared_ptr<Shared> fS;
};

// ---- the parts, for the tests ----
// the addresses of a page's icons, best first (the large touch icon, large PNGs, the small favicon), then the usual places
std::vector<std::string> iconLinks(const std::string& html, const std::string& site);
extern const char* const kPlugListUrl;

}  // namespace fn::plug
