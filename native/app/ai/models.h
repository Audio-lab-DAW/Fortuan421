// Fortuan Native (task NUI stage 15): files downloaded on first use: neural models (stem splitter), the ONNX Runtime
// library, and the Cortex instrument models (port of desktop/cortex-models.js). Everything lands in
// <settings>/models/<id>/<file>, written as .part and renamed only when whole and (where a checksum is known) checked,
// so a broken download never leaves a half file. Blocking calls: run them from Jobs.
#pragma once
#include <atomic>
#include <functional>
#include <string>
#include <vector>

#include "ai/net.h"
#include "frame/json.h"

namespace fn::ai {

struct ModelFile {
  std::string id;        // folder name ("ort-1.22.0", "htdemucs", "cortex-violin")
  std::string file;      // saved file name inside the folder
  std::string url;
  std::string sha256;    // of the downloaded file ("" = not pinned; size and loadability are the check)
  std::string member;    // path inside a .tgz / .zip to keep ("" = the download is the file)
  double mb = 0;         // download size, for the progress text
  std::string licence;
};

using Progress = std::function<void(double frac, double mb)>;

class ModelStore {
 public:
  ModelStore(std::string root, Http* http) : fRoot(std::move(root)), fHttp(http) {}
  const std::string& root() const { return fRoot; }
  std::string pathOf(const ModelFile& f) const;
  bool installed(const ModelFile& f) const;
  // Downloads (and unpacks) if missing; true = pathOf(f) is ready. Safe to call when installed (returns at once).
  bool fetch(const ModelFile& f, const Progress& p, const std::atomic<bool>& cancel, std::string& err);
  bool remove(const ModelFile& f);
  Http* http() const { return fHttp; }

  // The official ONNX Runtime 1.22.0 build for a platform ("mac-arm64", "mac-x64", "win-x64", "linux-x64").
  static ModelFile onnxRuntime(const std::string& platform);

 private:
  std::string fRoot;
  Http* fHttp;
};

// One member out of an archive in memory (gzip'd tar or zip). false = not found / damaged.
bool extractMember(const std::string& archive, const std::string& member, std::string& out, std::string& err);

// ---- Cortex model store (desktop/cortex-models.js): manifest cortex-models.json on the release 'cortex-models'.
struct CortexModel {
  std::string id, name, group, note, licence;
  double bytes = 0;
  bool have = false, update = false;
  std::vector<ModelFile> files;  // the decoder (<id>.cortex, the Light one on an Intel Mac) and its performer
};

class CortexStore {
 public:
  CortexStore(ModelStore& s, std::string platform) : fS(s), fLight(platform == "mac-x64") {}
  // Fresh from the release when online (one question a minute), else the copy kept on disk.
  bool refresh(std::string& err, bool* online = nullptr);
  bool readManifest(const frame::Json& m);  // tests: a manifest without the network
  const std::vector<CortexModel>& models() const { return fModels; }
  bool download(const std::string& id, const Progress& p, const std::atomic<bool>& cancel, std::string& err);
  bool installed(const std::string& id) const;
  static bool offers(const std::string& id);  // one of the real instruments in Cortex's list, not built into the engine
  std::string decoderPath(const std::string& id) const;  // for the scene's "mapath".."mdpath"
  std::vector<std::string> releaseUrls() const;

 private:
  std::string dir() const;
  ModelStore& fS;
  bool fLight;
  std::vector<CortexModel> fModels;
  double fAskedAt = -1e9;
};

}  // namespace fn::ai
