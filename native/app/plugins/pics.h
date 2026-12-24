// Fortuan Native: finds a picture for every plug-in of the scan list and keeps it small on disk (devices/plug_pics.h draws them).
// Where a picture comes from, the first that is there:
//   1. the picture of its window that a VST3 brings along (Contents/Resources/Snapshots),
//   2. its own logo: the icon of its bundle, of the maker's app of the same name (Kontakt 8.app), or of its Audio Unit. An icon
//      several of a maker's plug-ins share is the maker's logo and only used after 3; one that several makers use says nothing,
//   3. a picture Fortuan took of its window (PicWork::shot),
//   4. nothing: the Browser draws its initials in the maker's colour.
// Only files are read here, never a plug-in's code. All of it runs on one low-priority thread that ends when it is done;
// what is found is kept in <settings>/plug-pics/ and looked for again only when the plug-in's file changed.
#pragma once
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "devices/plug_pics.h"

namespace fn::plug {

struct PicWant {  // a plug-in to have a picture of
  std::string type;                     // dev::plugType(path, uid)
  std::string path, uid, name, vendor;
  std::string stamp;                    // changes when the plug-in is updated
  bool alone = true;                    // the only plug-in in its file
};

struct PicGot {
  std::string type;
  dev::PlugPic pic;
  int shots = 0;                        // pictures taken of the window of this version
  bool wantsShot = true;                // nothing better than a picture of its window can come
  bool ended = false;                   // the answer to picture()
};

class PicWork {
 public:
  // wake: called on the worker's thread when take() has something
  PicWork(std::string dir, std::function<void()> wake);
  ~PicWork();
  void look(std::vector<PicWant> all);                                     // the whole list; answers for every one of them
  void large(const std::string& type);                                     // the large image, too
  void shot(const std::string& type, const std::string& rawFile);          // a picture of its window (writeRaw's format); the file is taken away
  // take() writes rawFile on the worker's thread and may be slow (a plug-in in a process of its own); then as shot()
  // stop: true by then = the user ended it, so nothing is noted as failed
  void picture(const std::string& type, const std::string& rawFile, std::function<bool()> take, std::shared_ptr<std::atomic<bool>> stop = nullptr);
  std::vector<PicGot> take();                                              // UI thread
  bool idle() const;
  bool wait(double seconds);                                               // tests: until idle

 private:
  struct Shared;
  std::shared_ptr<Shared> fS;
};

// ---- the parts, for the tests ----
struct RawPic { std::string bytes; enum Kind { None, Snapshot, Icon } kind = None; };
RawPic findPic(const PicWant& w, const std::map<std::string, std::string>& apps);
std::map<std::string, std::string> findApps(const std::vector<std::string>& folders);  // "kontakt8" -> the app's path
std::string plainName(const std::string& s);                                            // small letters and digits only
std::string bundleIcon(const std::string& bundle);                                      // the bytes of a bundle's icon file
sk_sp<SkImage> decodePic(const std::string& bytes);                                     // png, jpeg, webp, ico, icns; null = not a picture
sk_sp<SkImage> readRaw(const std::string& file);                                        // "FNPX", width, height (uint32), then RGBA rows
bool plainImage(const SkImage* im);
sk_sp<SkImage> fitPic(const sk_sp<SkImage>& im, int w, int h);                          // without its empty margin, whole inside w x h, never larger
bool writePicPng(const std::string& file, const SkImage* im);                                                     // one colour, or nothing at all
// the icon macOS has for an Audio Unit ("au:" and its codes) as PNG bytes; "" = none (icon_mac.mm)
std::string audioUnitIcon(const std::string& path);

}  // namespace fn::plug
